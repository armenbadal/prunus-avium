#include <catch2/catch_test_macros.hpp>

#include "test_ast.hxx"
#include "test_codegen.hxx"

#include <iterator>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

using namespace avium;
using namespace avium::test;

TEST_CASE("call harness finds predeclared subroutines", "[codegen-calls]")
{
    auto compiled = compileSource(
        "SUB Helper\n"
        "END SUB\n"
        "SUB Main\n"
        "END SUB\n");

    const auto* helper = subroutineFunction(compiled, "Helper");
    CHECK(helper->hasInternalLinkage());
    CHECK(helper->getReturnType()->isVoidTy());
    CHECK(callInstructionsIn(*helper).empty());
    CHECK(callInstructionsIn(*mainFunction(compiled)).empty());
}

TEST_CASE("call harness locates AST call and apply nodes", "[codegen-calls]")
{
    auto apply = node<Apply>("Helper", NodeList<Expression>{}, 9);
    auto returned = node<Return>(std::move(apply), 9);
    auto call = node<Call>("Helper", NodeList<Expression>{}, 7);
    auto main = node<Subroutine>("Main", NodeList<Parameter>{}, nullptr,
        node<Sequence>(NodeList<Statement>{std::move(call), std::move(returned)}, 1), 1);
    auto program = node<Program>(NodeList<Subroutine>{std::move(main)}, 1);

    const auto* foundCall = findCall(*program);
    REQUIRE(foundCall != nullptr);
    CHECK(foundCall->line == 7);

    const auto* foundApply = findApply(*program);
    REQUIRE(foundApply != nullptr);
    CHECK(foundApply->line == 9);
}

TEST_CASE("CALL emits a procedure call without arguments", "[codegen-calls]")
{
    auto compiled = compileSource(
        "SUB Touch\n"
        "END SUB\n"
        "SUB Main\n"
        "CALL Touch\n"
        "END SUB\n");

    const auto* touch = subroutineFunction(compiled, "Touch");
    const auto* main = mainFunction(compiled);
    const auto* call = firstCallTo(*main, *touch);
    REQUIRE(call != nullptr);
    CHECK(call->getType()->isVoidTy());
    CHECK(call->arg_empty());
    CHECK(call->getCalledFunction() == touch);
    CHECK(callInstructionsIn(*main).size() == 1);
}

TEST_CASE("CALL evaluates and passes multiple scalar arguments", "[codegen-calls]")
{
    auto compiled = compileSource(
        "SUB Note(a AS REAL, b AS REAL)\n"
        "END SUB\n"
        "SUB Main\n"
        "CALL Note 1 + 2, 3 * 4\n"
        "END SUB\n");

    const auto* note = subroutineFunction(compiled, "Note");
    const auto* main = mainFunction(compiled);
    const auto* call = firstCallTo(*main, *note);
    REQUIRE(call != nullptr);
    CHECK(call->getType()->isVoidTy());
    REQUIRE(call->arg_size() == 2);
    CHECK(call->getArgOperand(0)->getType()->isDoubleTy());
    CHECK(call->getArgOperand(1)->getType()->isDoubleTy());
}

TEST_CASE("CALL works inside nested control flow", "[codegen-calls]")
{
    auto compiled = compileSource(
        "SUB Note(x AS REAL)\n"
        "END SUB\n"
        "SUB Main\n"
        "DIM i AS REAL\n"
        "IF TRUE THEN\n"
        "CALL Note 1\n"
        "END IF\n"
        "WHILE i < 1\n"
        "CALL Note 2\n"
        "LET i = i + 1\n"
        "END WHILE\n"
        "FOR j = 1 TO 2\n"
        "CALL Note 3\n"
        "END FOR\n"
        "END SUB\n");

    const auto* note = subroutineFunction(compiled, "Note");
    const auto* main = mainFunction(compiled);
    const auto calls = callInstructionsIn(*main);
    REQUIRE(calls.size() == 3);
    for( const auto* call : calls )
        CHECK(call->getCalledFunction() == note);
}

TEST_CASE("Apply emits a scalar REAL function call", "[codegen-calls]")
{
    auto compiled = compileSource(
        "SUB Add(a AS REAL, b AS REAL) AS REAL\n"
        "RETURN a + b\n"
        "END SUB\n"
        "SUB Main\n"
        "DIM x AS REAL\n"
        "LET x = Add(1, 2)\n"
        "END SUB\n");

    const auto* add = subroutineFunction(compiled, "Add");
    const auto* main = mainFunction(compiled);
    const auto* call = firstCallTo(*main, *add);
    REQUIRE(call != nullptr);
    CHECK(call->getType()->isDoubleTy());
    REQUIRE(call->arg_size() == 2);
    CHECK(callInstructionsIn(*main).size() == 1);
}

TEST_CASE("Apply emits a scalar BOOL function call", "[codegen-calls]")
{
    auto compiled = compileSource(
        "SUB IsPositive(x AS REAL) AS BOOL\n"
        "IF x > 0 THEN\n"
        "RETURN TRUE\n"
        "END IF\n"
        "RETURN FALSE\n"
        "END SUB\n"
        "SUB Main\n"
        "DIM flag AS BOOL\n"
        "LET flag = IsPositive(1)\n"
        "END SUB\n");

    const auto* predicate = subroutineFunction(compiled, "IsPositive");
    const auto* main = mainFunction(compiled);
    const auto* call = firstCallTo(*main, *predicate);
    REQUIRE(call != nullptr);
    CHECK(call->getType()->isIntegerTy(1));
    REQUIRE(call->arg_size() == 1);
}

TEST_CASE("Apply orders nested calls left to right", "[codegen-calls]")
{
    auto compiled = compileSource(
        "SUB Mul(a AS REAL, b AS REAL) AS REAL\n"
        "RETURN a * b\n"
        "END SUB\n"
        "SUB Add(a AS REAL, b AS REAL) AS REAL\n"
        "RETURN a + b\n"
        "END SUB\n"
        "SUB Main\n"
        "DIM x AS REAL\n"
        "LET x = Add(Mul(2, 3), 4)\n"
        "END SUB\n");

    const auto* mul = subroutineFunction(compiled, "Mul");
    const auto* add = subroutineFunction(compiled, "Add");
    const auto* main = mainFunction(compiled);
    const auto calls = callInstructionsIn(*main);
    REQUIRE(calls.size() == 2);
    CHECK(calls[0]->getCalledFunction() == mul);
    CHECK(calls[1]->getCalledFunction() == add);
}

TEST_CASE("Apply evaluates argument calls left to right", "[codegen-calls]")
{
    auto compiled = compileSource(
        "SUB First(x AS REAL) AS REAL\n"
        "RETURN x\n"
        "END SUB\n"
        "SUB Second(x AS REAL) AS REAL\n"
        "RETURN x\n"
        "END SUB\n"
        "SUB Third(x AS REAL) AS REAL\n"
        "RETURN x\n"
        "END SUB\n"
        "SUB Combine(a AS REAL, b AS REAL, c AS REAL) AS REAL\n"
        "RETURN a + b + c\n"
        "END SUB\n"
        "SUB Main\n"
        "DIM result AS REAL\n"
        "LET result = Combine(First(1), Second(2), Third(3))\n"
        "END SUB\n");

    const auto* main = mainFunction(compiled);
    const auto* body = &*std::next(main->begin());
    const auto order = callOrderIn(*body);
    REQUIRE(order.size() == 4);
    CHECK(order[0] == subroutineFunction(compiled, "First")->getName().str());
    CHECK(order[1] == subroutineFunction(compiled, "Second")->getName().str());
    CHECK(order[2] == subroutineFunction(compiled, "Third")->getName().str());
    CHECK(order[3] == subroutineFunction(compiled, "Combine")->getName().str());
}

TEST_CASE("CALL and Apply support five scalar arguments", "[codegen-calls]")
{
    auto compiled = compileSource(
        "SUB Sink(a AS REAL, b AS REAL, c AS REAL, d AS REAL, e AS REAL)\n"
        "END SUB\n"
        "SUB Sum5(a AS REAL, b AS REAL, c AS REAL, d AS REAL, e AS REAL) AS REAL\n"
        "RETURN a + b + c + d + e\n"
        "END SUB\n"
        "SUB Main\n"
        "DIM total AS REAL\n"
        "CALL Sink 1, 2, 3, 4, 5\n"
        "LET total = Sum5(1, 2, 3, 4, 5)\n"
        "END SUB\n");

    const auto* main = mainFunction(compiled);
    const auto* sink = firstCallTo(*main, *subroutineFunction(compiled, "Sink"));
    const auto* sum = firstCallTo(*main, *subroutineFunction(compiled, "Sum5"));
    REQUIRE(sink != nullptr);
    REQUIRE(sum != nullptr);
    CHECK(sink->arg_size() == 5);
    CHECK(sum->arg_size() == 5);
}

TEST_CASE("Apply in the right operand of AND stays guarded", "[codegen-calls]")
{
    auto compiled = compileSource(
        "SUB Guard() AS BOOL\n"
        "RETURN TRUE\n"
        "END SUB\n"
        "SUB Main\n"
        "DIM flag AS BOOL\n"
        "LET flag = FALSE AND Guard()\n"
        "END SUB\n");

    const auto* guard = subroutineFunction(compiled, "Guard");
    const auto* main = mainFunction(compiled);
    const auto* call = firstCallTo(*main, *guard);
    REQUIRE(call != nullptr);

    const auto* block = call->getParent();
    REQUIRE(block != nullptr);
    CHECK(block != &main->getEntryBlock());
    const auto* predecessor = block->getSinglePredecessor();
    REQUIRE(predecessor != nullptr);
    const auto* branch = llvm::dyn_cast<llvm::CondBrInst>(predecessor->getTerminator());
    REQUIRE(branch != nullptr);
    CHECK(branch->getSuccessor(0) == block);
    CHECK(branch->getSuccessor(1) != block);
}

TEST_CASE("Apply in the right operand of OR stays guarded", "[codegen-calls]")
{
    auto compiled = compileSource(
        "SUB Guard() AS BOOL\n"
        "RETURN TRUE\n"
        "END SUB\n"
        "SUB Main\n"
        "DIM flag AS BOOL\n"
        "LET flag = TRUE OR Guard()\n"
        "END SUB\n");

    const auto* guard = subroutineFunction(compiled, "Guard");
    const auto* main = mainFunction(compiled);
    const auto* call = firstCallTo(*main, *guard);
    REQUIRE(call != nullptr);

    const auto* block = call->getParent();
    REQUIRE(block != nullptr);
    CHECK(block != &main->getEntryBlock());
    const auto* predecessor = block->getSinglePredecessor();
    REQUIRE(predecessor != nullptr);
    const auto* branch = llvm::dyn_cast<llvm::CondBrInst>(predecessor->getTerminator());
    REQUIRE(branch != nullptr);
    CHECK(branch->getSuccessor(0) != block);
    CHECK(branch->getSuccessor(1) == block);
}

TEST_CASE("forward and mutual calls target the right functions", "[codegen-calls]")
{
    auto compiled = compileSource(
        "SUB Forward() AS REAL\n"
        "RETURN Later(21)\n"
        "END SUB\n"
        "SUB Later(x AS REAL) AS REAL\n"
        "RETURN x * 2\n"
        "END SUB\n"
        "SUB IsEven(n AS REAL) AS BOOL\n"
        "IF n = 0 THEN\n"
        "RETURN TRUE\n"
        "END IF\n"
        "RETURN IsOdd(n - 1)\n"
        "END SUB\n"
        "SUB IsOdd(n AS REAL) AS BOOL\n"
        "IF n = 0 THEN\n"
        "RETURN FALSE\n"
        "END IF\n"
        "RETURN IsEven(n - 1)\n"
        "END SUB\n"
        "SUB Main\n"
        "END SUB\n");

    const auto* forward = subroutineFunction(compiled, "Forward");
    const auto* later = subroutineFunction(compiled, "Later");
    const auto* even = subroutineFunction(compiled, "IsEven");
    const auto* odd = subroutineFunction(compiled, "IsOdd");

    CHECK(firstCallTo(*forward, *later) != nullptr);
    CHECK(firstCallTo(*even, *odd) != nullptr);
    CHECK(firstCallTo(*odd, *even) != nullptr);
}

TEST_CASE("recursive calls target the same function", "[codegen-calls]")
{
    auto compiled = compileSource(
        "SUB Fact(n AS REAL) AS REAL\n"
        "IF n <= 1 THEN\n"
        "RETURN 1\n"
        "END IF\n"
        "RETURN n * Fact(n - 1)\n"
        "END SUB\n"
        "SUB Main\n"
        "END SUB\n");

    const auto* fact = subroutineFunction(compiled, "Fact");
    CHECK(firstCallTo(*fact, *fact) != nullptr);
}

TEST_CASE("CALL reports a missing callee binding", "[codegen-calls]")
{
    auto analyzed = analyzeSource(
        "SUB Note(x AS REAL)\n"
        "END SUB\n"
        "SUB Main\n"
        "CALL Note 1\n"
        "END SUB\n");

    const auto* call = findCall(*analyzed.program);
    REQUIRE(call != nullptr);
    analyzed.model.bind(call->id(), UnknownSymbol);

    llvm::LLVMContext context;
    auto result = IRCodeGen{context, *analyzed.program, analyzed.symbols, analyzed.model}.generate();
    REQUIRE_FALSE(result);
    CHECK(std::get<0>(result.error()) == call->line);
    CHECK(std::get<1>(result.error()).find("valid callee binding") != std::string::npos);
}

TEST_CASE("CALL rejects a non-subroutine callee binding", "[codegen-calls]")
{
    auto analyzed = analyzeSource(
        "SUB Note(x AS REAL)\n"
        "END SUB\n"
        "SUB Main\n"
        "CALL Note 1\n"
        "END SUB\n");

    const auto* note = findSubroutine(*analyzed.program, "Note");
    REQUIRE(note != nullptr);
    const auto parameterId = analyzed.model.symbol(note->_parameters.front()->id());
    REQUIRE(parameterId.has_value());

    const auto* call = findCall(*analyzed.program);
    REQUIRE(call != nullptr);
    analyzed.model.bind(call->id(), *parameterId);

    llvm::LLVMContext context;
    auto result = IRCodeGen{context, *analyzed.program, analyzed.symbols, analyzed.model}.generate();
    REQUIRE_FALSE(result);
    CHECK(std::get<0>(result.error()) == call->line);
    CHECK(std::get<1>(result.error()).find("subroutine callee") != std::string::npos);
}

TEST_CASE("CALL rejects an invalid callee symbol id", "[codegen-calls]")
{
    auto analyzed = analyzeSource(
        "SUB Note(x AS REAL)\n"
        "END SUB\n"
        "SUB Main\n"
        "CALL Note 1\n"
        "END SUB\n");

    const auto* call = findCall(*analyzed.program);
    REQUIRE(call != nullptr);
    analyzed.model.bind(call->id(), static_cast<SymbolId>(analyzed.symbols.size() + 1));

    llvm::LLVMContext context;
    auto result = IRCodeGen{context, *analyzed.program, analyzed.symbols, analyzed.model}.generate();
    REQUIRE_FALSE(result);
    CHECK(std::get<0>(result.error()) == call->line);
    CHECK(std::get<1>(result.error()).find("valid callee binding") != std::string::npos);
}

TEST_CASE("Apply reports a missing callee binding", "[codegen-calls]")
{
    auto analyzed = analyzeSource(
        "SUB Helper(x AS REAL) AS REAL\n"
        "RETURN x\n"
        "END SUB\n"
        "SUB Main\n"
        "DIM y AS REAL\n"
        "LET y = Helper(1)\n"
        "END SUB\n");

    const auto* apply = findApply(*analyzed.program);
    REQUIRE(apply != nullptr);
    analyzed.model.bind(apply->id(), UnknownSymbol);

    llvm::LLVMContext context;
    auto result = IRCodeGen{context, *analyzed.program, analyzed.symbols, analyzed.model}.generate();
    REQUIRE_FALSE(result);
    CHECK(std::get<0>(result.error()) == apply->line);
    CHECK(std::get<1>(result.error()).find("valid callee binding") != std::string::npos);
}

TEST_CASE("builtin calls return a phase error", "[codegen-calls]")
{
    auto analyzed = analyzeSource(
        "SUB Main\n"
        "CALL Print \"hello\"\n"
        "END SUB\n");

    llvm::LLVMContext context;
    auto result = IRCodeGen{context, *analyzed.program, analyzed.symbols, analyzed.model}.generate();
    REQUIRE_FALSE(result);
    CHECK(std::get<1>(result.error()).find("built-in subroutine calls") != std::string::npos);
}

TEST_CASE("TEXT-returning functions return a phase error", "[codegen-calls]")
{
    auto analyzed = analyzeSource(
        "SUB TextValue() AS TEXT\n"
        "RETURN \"hello\"\n"
        "END SUB\n"
        "SUB Main\n"
        "END SUB\n");

    llvm::LLVMContext context;
    auto result = IRCodeGen{context, *analyzed.program, analyzed.symbols, analyzed.model}.generate();
    REQUIRE_FALSE(result);
    CHECK(std::get<1>(result.error()).find("scalar return types only") != std::string::npos);
}

TEST_CASE("TEXT parameters return a phase error", "[codegen-calls]")
{
    auto analyzed = analyzeSource(
        "SUB TextArg(x AS TEXT)\n"
        "END SUB\n"
        "SUB Main\n"
        "END SUB\n");

    llvm::LLVMContext context;
    auto result = IRCodeGen{context, *analyzed.program, analyzed.symbols, analyzed.model}.generate();
    REQUIRE_FALSE(result);
    CHECK(std::get<1>(result.error()).find("scalar storage only") != std::string::npos);
}

TEST_CASE("subroutine declaration reports a missing binding", "[codegen-calls]")
{
    auto compiled = compileSource(
        "SUB Helper\n"
        "END SUB\n"
        "SUB Main\n"
        "END SUB\n");

    auto* helper = findSubroutine(*compiled.program, "Helper");
    REQUIRE(helper != nullptr);
    compiled.model.bind(helper->id(), UnknownSymbol);

    auto result = IRCodeGen{*compiled.context, *compiled.program, compiled.symbols, compiled.model}.generate();
    REQUIRE_FALSE(result);
    CHECK(std::get<0>(result.error()) == helper->line);
    CHECK(std::get<1>(result.error()).find("valid subroutine symbol") != std::string::npos);
}

TEST_CASE("subroutine declaration rejects an invalid symbol id", "[codegen-calls]")
{
    auto compiled = compileSource(
        "SUB Helper\n"
        "END SUB\n"
        "SUB Main\n"
        "END SUB\n");

    auto* helper = findSubroutine(*compiled.program, "Helper");
    REQUIRE(helper != nullptr);
    compiled.model.bind(helper->id(), static_cast<SymbolId>(compiled.symbols.size() + 1));

    auto result = IRCodeGen{*compiled.context, *compiled.program, compiled.symbols, compiled.model}.generate();
    REQUIRE_FALSE(result);
    CHECK(std::get<0>(result.error()) == helper->line);
    CHECK(std::get<1>(result.error()).find("valid subroutine symbol") != std::string::npos);
}

TEST_CASE("parameter declaration reports a missing binding", "[codegen-calls]")
{
    auto compiled = compileSource(
        "SUB Echo(x AS REAL) AS REAL\n"
        "RETURN x\n"
        "END SUB\n"
        "SUB Main\n"
        "END SUB\n");

    auto* echo = findSubroutine(*compiled.program, "Echo");
    REQUIRE(echo != nullptr);
    REQUIRE(echo->_parameters.size() == 1);
    compiled.model.bind(echo->_parameters.front()->id(), UnknownSymbol);

    auto result = IRCodeGen{*compiled.context, *compiled.program, compiled.symbols, compiled.model}.generate();
    REQUIRE_FALSE(result);
    CHECK(std::get<0>(result.error()) == echo->_parameters.front()->line);
    CHECK(std::get<1>(result.error()).find("valid variable symbol") != std::string::npos);
}
