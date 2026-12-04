#include <catch2/catch_test_macros.hpp>

#include "test_ast.hxx"
#include "test_codegen.hxx"

#include <string>
#include <string_view>
#include <tuple>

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
