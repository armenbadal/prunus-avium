#include <catch2/catch_test_macros.hpp>

#include "ircodegen.hxx"
#include "parser.hxx"
#include "semantic.hxx"
#include "test_ast.hxx"

#include <llvm/IR/Constants.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>

#include <cstddef>
#include <iterator>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

using namespace avium;
using test::NodeList;

namespace {

// LLVMContext-ը պետք է ապրի module-ից երկար,
// դրա համար այն պահվում է Compiled-ում։
struct Compiled {
    std::unique_ptr<llvm::LLVMContext> context;
    std::unique_ptr<llvm::Module> module;
    std::unique_ptr<Program> program;
    SymbolTable symbols;
    SemanticModel model;
};

Compiled compile(Program::Ptr program)
{
    SymbolTable symbols;
    SemanticModel model;
    Diagnostics diagnostics;
    SemanticContext semanticContext{symbols, model, diagnostics};
    SemanticAnalyzer analyzer{semanticContext};
    REQUIRE(analyzer.analyze(*program));

    auto context = std::make_unique<llvm::LLVMContext>();
    auto generated = IRCodeGen{*context, *program, symbols, model}.generate();
    REQUIRE(generated);
    return Compiled{std::move(context), std::move(*generated), std::move(program), std::move(symbols), std::move(model)};
}

Compiled compileSource(std::string_view source)
{
    std::istringstream input{std::string{source}};
    Scanner scanner{input};
    Diagnostics diagnostics;
    Parser parser{scanner, diagnostics};
    auto program = parser.parse();
    REQUIRE(diagnostics.count() == 0);
    return compile(std::move(program));
}

const llvm::Function* mainFunction(const Compiled& compiled)
{
    const auto entryPoint = compiled.model.entryPoint();
    REQUIRE(entryPoint.has_value());
    return compiled.module->getFunction("avium.subroutine." + std::to_string(*entryPoint));
}

Compiled compileArithmetic(std::string_view operation)
{
    return compileSource("SUB Main\n"
                         "DIM a AS REAL\n"
                         "DIM b AS REAL\n"
                         "DIM x AS REAL\n"
                         "LET a = 1\n"
                         "LET b = 2\n"
                         "LET x = a " +
        std::string{operation} + " b\n"
                                 "END SUB\n");
}

Compiled compileComparison(std::string_view operation)
{
    return compileSource("SUB Main\n"
                         "DIM a AS REAL\n"
                         "DIM b AS REAL\n"
                         "DIM flag AS BOOL\n"
                         "LET a = 1\n"
                         "LET b = 2\n"
                         "LET flag = a " +
        std::string{operation} + " b\n"
                                 "END SUB\n");
}

std::vector<const llvm::StoreInst*> storesIn(const llvm::BasicBlock& block)
{
    std::vector<const llvm::StoreInst*> stores;
    for( const auto& instruction : block )
        if( const auto* store = llvm::dyn_cast<llvm::StoreInst>(&instruction) )
            stores.push_back(store);
    return stores;
}

std::size_t allocasIn(const llvm::BasicBlock& block)
{
    std::size_t allocas = 0;
    for( const auto& instruction : block )
        if( llvm::isa<llvm::AllocaInst>(instruction) )
            ++allocas;
    return allocas;
}

std::vector<const llvm::LoadInst*> loadsIn(const llvm::BasicBlock& block)
{
    std::vector<const llvm::LoadInst*> loads;
    for( const auto& instruction : block )
        if( const auto* load = llvm::dyn_cast<llvm::LoadInst>(&instruction) )
            loads.push_back(load);
    return loads;
}

const llvm::Value* lastStoredValue(const llvm::Function& function)
{
    REQUIRE(function.size() == 3);
    const auto stores = storesIn(*std::next(function.begin()));
    REQUIRE(!stores.empty());
    return stores.back()->getValueOperand();
}

} // namespace

TEST_CASE("IR code generator stores scalar parameters in entry", "[ircodegen][codegen-scalar]")
{
    auto helper = node<Subroutine>("Helper",
        NodeList<Parameter>{test::scalarDeclaration<Parameter>("x", ScalarType::Name::Real, 2),
            test::scalarDeclaration<Parameter>("flag", ScalarType::Name::Bool, 2)},
        nullptr, node<Sequence>(NodeList<Statement>{}, 1), 1);
    const auto helperId = helper->id();
    auto main = node<Subroutine>("Main", NodeList<Parameter>{}, nullptr,
        node<Sequence>(NodeList<Statement>{}, 1), 1);
    auto compiled = compile(
        node<Program>(NodeList<Subroutine>{std::move(helper), std::move(main)}, 1));

    const auto helperSymbol = compiled.model.symbol(helperId);
    REQUIRE(helperSymbol.has_value());

    const auto* function = compiled.module->getFunction(
        "avium.subroutine." + std::to_string(*helperSymbol));
    REQUIRE(function != nullptr);
    REQUIRE(function->size() == 3);
    const auto& entry = function->getEntryBlock();
    CHECK(allocasIn(entry) == 2);

    const auto stores = storesIn(entry);
    REQUIRE(stores.size() == 2);
    CHECK(stores[0]->getValueOperand() == function->getArg(0));
    CHECK(stores[1]->getValueOperand() == function->getArg(1));
    CHECK(llvm::isa<llvm::AllocaInst>(stores[0]->getPointerOperand()));
    CHECK(llvm::isa<llvm::AllocaInst>(stores[1]->getPointerOperand()));
    CHECK(llvm::isa<llvm::UncondBrInst>(entry.getTerminator()));
}

TEST_CASE("IR code generator initializes scalar DIM storage", "[ircodegen][codegen-scalar]")
{
    auto declaration = test::scalarDeclaration("value", ScalarType::Name::Real, 3);
    auto main = node<Subroutine>("Main", NodeList<Parameter>{}, nullptr,
        node<Sequence>(NodeList<Statement>{std::move(declaration)}, 1), 1);
    auto compiled = compile(node<Program>(NodeList<Subroutine>{std::move(main)}, 1));

    const auto* function = compiled.module->getFunction(
        "avium.subroutine." + std::to_string(*compiled.model.entryPoint()));
    REQUIRE(function != nullptr);
    REQUIRE(function->size() == 3);

    const auto& entry = function->getEntryBlock();
    CHECK(allocasIn(entry) == 1);

    const auto entryStores = storesIn(entry);
    REQUIRE(entryStores.size() == 1);
    const auto* entryDefault = llvm::dyn_cast<llvm::ConstantFP>(entryStores[0]->getValueOperand());
    REQUIRE(entryDefault != nullptr);
    CHECK(entryDefault->isZero());

    const auto& body = *std::next(function->begin());
    const auto bodyStores = storesIn(body);
    REQUIRE(bodyStores.size() == 1);
    const auto* bodyDefault = llvm::dyn_cast<llvm::ConstantFP>(bodyStores[0]->getValueOperand());
    REQUIRE(bodyDefault != nullptr);
    CHECK(bodyDefault->isZero());
    CHECK(bodyStores[0]->getPointerOperand() == entryStores[0]->getPointerOperand());
}

TEST_CASE("IR code generator initializes scalar BOOL DIM storage", "[ircodegen][codegen-scalar]")
{
    auto declaration = test::scalarDeclaration("flag", ScalarType::Name::Bool, 3);
    auto main = node<Subroutine>("Main", NodeList<Parameter>{}, nullptr,
        node<Sequence>(NodeList<Statement>{std::move(declaration)}, 1), 1);
    auto compiled = compile(node<Program>(NodeList<Subroutine>{std::move(main)}, 1));

    const auto* function = compiled.module->getFunction(
        "avium.subroutine." + std::to_string(*compiled.model.entryPoint()));
    REQUIRE(function != nullptr);
    REQUIRE(function->size() == 3);

    const auto& entry = function->getEntryBlock();
    const auto entryStores = storesIn(entry);
    REQUIRE(entryStores.size() == 1);
    const auto* entryDefault = llvm::dyn_cast<llvm::ConstantInt>(entryStores[0]->getValueOperand());
    REQUIRE(entryDefault != nullptr);
    CHECK(entryDefault->isZero());

    const auto bodyStores = storesIn(*std::next(function->begin()));
    REQUIRE(bodyStores.size() == 1);
    const auto* bodyDefault = llvm::dyn_cast<llvm::ConstantInt>(bodyStores[0]->getValueOperand());
    REQUIRE(bodyDefault != nullptr);
    CHECK(bodyDefault->isZero());
    CHECK(bodyStores[0]->getPointerOperand() == entryStores[0]->getPointerOperand());
}

TEST_CASE("IR code generator rejects non-scalar storage in the scalar phase", "[ircodegen][codegen-scalar]")
{
    auto declaration = test::scalarDeclaration("value", ScalarType::Name::Text, 3);
    auto main = node<Subroutine>("Main", NodeList<Parameter>{}, nullptr,
        node<Sequence>(NodeList<Statement>{std::move(declaration)}, 1), 1);
    auto program = node<Program>(NodeList<Subroutine>{std::move(main)}, 1);
    SymbolTable symbols;
    SemanticModel model;
    Diagnostics diagnostics;
    SemanticContext semanticContext{symbols, model, diagnostics};
    SemanticAnalyzer analyzer{semanticContext};
    REQUIRE(analyzer.analyze(*program));

    llvm::LLVMContext context;
    auto result = IRCodeGen{context, *program, symbols, model}.generate();

    REQUIRE_FALSE(result);
    CHECK(std::get<0>(result.error()) == 3);
    CHECK(std::get<1>(result.error()).find("scalar storage only") != std::string::npos);
}

TEST_CASE("IR code generator rejects array storage in the scalar phase", "[ircodegen][codegen-scalar]")
{
    auto declaration = test::arrayDeclaration("values", node<Number>(3.0, 3),
        ScalarType::Name::Real, 3);
    auto main = node<Subroutine>("Main", NodeList<Parameter>{}, nullptr,
        node<Sequence>(NodeList<Statement>{std::move(declaration)}, 1), 1);
    auto program = node<Program>(NodeList<Subroutine>{std::move(main)}, 1);
    SymbolTable symbols;
    SemanticModel model;
    Diagnostics diagnostics;
    SemanticContext semanticContext{symbols, model, diagnostics};
    SemanticAnalyzer analyzer{semanticContext};
    REQUIRE(analyzer.analyze(*program));

    llvm::LLVMContext context;
    auto result = IRCodeGen{context, *program, symbols, model}.generate();

    REQUIRE_FALSE(result);
    CHECK(std::get<0>(result.error()) == 3);
    CHECK(std::get<1>(result.error()).find("scalar storage only") != std::string::npos);
}

TEST_CASE("IR code generator lowers scalar LET with a constant", "[ircodegen][codegen-scalar]")
{
    auto declaration = test::scalarDeclaration("x", ScalarType::Name::Real, 3);
    auto assignment = node<Let>(node<Variable>("x", 4), nullptr,
        node<Number>(1.5, 4), 4);
    auto main = node<Subroutine>("Main", NodeList<Parameter>{}, nullptr,
        node<Sequence>(NodeList<Statement>{std::move(declaration), std::move(assignment)}, 1), 1);
    auto compiled = compile(node<Program>(NodeList<Subroutine>{std::move(main)}, 1));

    const auto* function = compiled.module->getFunction(
        "avium.subroutine." + std::to_string(*compiled.model.entryPoint()));
    REQUIRE(function != nullptr);
    REQUIRE(function->size() == 3);
    const auto& entry = function->getEntryBlock();
    CHECK(allocasIn(entry) == 1);

    const auto stores = storesIn(*std::next(function->begin()));
    REQUIRE(stores.size() == 2);
    const auto* value = llvm::dyn_cast<llvm::ConstantFP>(stores.back()->getValueOperand());
    REQUIRE(value != nullptr);
    CHECK(value->getValueAPF().convertToDouble() == 1.5);
    CHECK(stores.back()->getPointerOperand() == stores.front()->getPointerOperand());
}

TEST_CASE("IR code generator lowers scalar LET with a variable", "[ircodegen][codegen-scalar]")
{
    auto first = test::scalarDeclaration("x", ScalarType::Name::Real, 3);
    auto second = test::scalarDeclaration("y", ScalarType::Name::Real, 3);
    auto assignment = node<Let>(node<Variable>("y", 4), nullptr,
        node<Variable>("x", 4), 4);
    auto main = node<Subroutine>("Main", NodeList<Parameter>{}, nullptr,
        node<Sequence>(NodeList<Statement>{std::move(first), std::move(second),
                           std::move(assignment)},
            1),
        1);
    auto compiled = compile(node<Program>(NodeList<Subroutine>{std::move(main)}, 1));

    const auto* function = compiled.module->getFunction(
        "avium.subroutine." + std::to_string(*compiled.model.entryPoint()));
    REQUIRE(function != nullptr);
    const auto& body = *std::next(function->begin());
    const auto loads = loadsIn(body);
    const auto stores = storesIn(body);
    REQUIRE(loads.size() == 1);
    REQUIRE(stores.size() == 3);
    CHECK(stores.back()->getValueOperand() == loads.front());
}

TEST_CASE("IR code generator lowers RETURN with a constant", "[ircodegen][codegen-scalar]")
{
    auto returnStatement = node<Return>(node<Number>(42.0, 3), 3);
    auto helper = node<Subroutine>("Value", NodeList<Parameter>{},
        node<ScalarType>(ScalarType::Name::Real, 3),
        node<Sequence>(NodeList<Statement>{std::move(returnStatement)}, 3), 3);
    const auto helperId = helper->id();
    auto main = node<Subroutine>("Main", NodeList<Parameter>{}, nullptr,
        node<Sequence>(NodeList<Statement>{}, 1), 1);
    auto compiled = compile(
        node<Program>(NodeList<Subroutine>{std::move(helper), std::move(main)}, 1));

    const auto helperSymbol = compiled.model.symbol(helperId);
    REQUIRE(helperSymbol.has_value());
    const auto* function = compiled.module->getFunction(
        "avium.subroutine." + std::to_string(*helperSymbol));
    REQUIRE(function != nullptr);
    REQUIRE(function->size() == 3);
    const auto& entry = function->getEntryBlock();
    CHECK(allocasIn(entry) == 1);

    const auto bodyStores = storesIn(*std::next(function->begin()));
    REQUIRE(bodyStores.size() == 1);
    const auto* value = llvm::dyn_cast<llvm::ConstantFP>(bodyStores.front()->getValueOperand());
    REQUIRE(value != nullptr);
    CHECK(value->getValueAPF().convertToDouble() == 42.0);

    const auto& cleanup = *std::next(std::next(function->begin()));
    const auto* result = llvm::dyn_cast<llvm::ReturnInst>(cleanup.getTerminator());
    REQUIRE(result != nullptr);
    const auto* loaded = llvm::dyn_cast<llvm::LoadInst>(result->getReturnValue());
    REQUIRE(loaded != nullptr);
    CHECK(llvm::isa<llvm::AllocaInst>(loaded->getPointerOperand()));
}

TEST_CASE("IR code generator lowers RETURN with a variable", "[ircodegen][codegen-scalar]")
{
    auto returnStatement = node<Return>(node<Variable>("x", 3), 3);
    auto parameter = test::scalarDeclaration<Parameter>("x", ScalarType::Name::Real, 3);
    auto helper = node<Subroutine>("Value", NodeList<Parameter>{std::move(parameter)},
        node<ScalarType>(ScalarType::Name::Real, 3),
        node<Sequence>(NodeList<Statement>{std::move(returnStatement)}, 3), 3);
    const auto helperId = helper->id();
    auto main = node<Subroutine>("Main", NodeList<Parameter>{}, nullptr,
        node<Sequence>(NodeList<Statement>{}, 1), 1);
    auto compiled = compile(
        node<Program>(NodeList<Subroutine>{std::move(helper), std::move(main)}, 1));

    const auto helperSymbol = compiled.model.symbol(helperId);
    REQUIRE(helperSymbol.has_value());
    const auto* function = compiled.module->getFunction(
        "avium.subroutine." + std::to_string(*helperSymbol));
    REQUIRE(function != nullptr);

    const auto& body = *std::next(function->begin());
    const auto loads = loadsIn(body);
    const auto stores = storesIn(body);
    REQUIRE(loads.size() == 1);
    REQUIRE(stores.size() == 1);
    CHECK(stores.front()->getValueOperand() == loads.front());
}

TEST_CASE("IR code generator skips statements after RETURN", "[ircodegen][codegen-scalar]")
{
    auto returnStatement = node<Return>(node<Number>(1.0, 3), 3);
    auto declaration = test::scalarDeclaration("x", ScalarType::Name::Real, 4);
    auto assignment = node<Let>(node<Variable>("x", 4), nullptr,
        node<Number>(2.0, 4), 4);
    auto helper = node<Subroutine>("Value", NodeList<Parameter>{},
        node<ScalarType>(ScalarType::Name::Real, 3),
        node<Sequence>(NodeList<Statement>{std::move(returnStatement),
                           std::move(declaration), std::move(assignment)},
            3),
        3);
    const auto helperId = helper->id();
    auto main = node<Subroutine>("Main", NodeList<Parameter>{}, nullptr,
        node<Sequence>(NodeList<Statement>{}, 1), 1);
    auto compiled = compile(
        node<Program>(NodeList<Subroutine>{std::move(helper), std::move(main)}, 1));

    const auto helperSymbol = compiled.model.symbol(helperId);
    REQUIRE(helperSymbol.has_value());
    const auto* function = compiled.module->getFunction(
        "avium.subroutine." + std::to_string(*helperSymbol));
    REQUIRE(function != nullptr);
    CHECK(storesIn(*std::next(function->begin())).size() == 1);
}

TEST_CASE("IR code generator lowers arithmetic operators", "[ircodegen][codegen-scalar]")
{
    SECTION("add")
    {
        auto compiled = compileArithmetic("+");
        const auto* value = lastStoredValue(*mainFunction(compiled));
        const auto* operation = llvm::dyn_cast<llvm::BinaryOperator>(value);
        REQUIRE(operation != nullptr);
        CHECK(operation->getOpcode() == llvm::Instruction::FAdd);
    }

    SECTION("subtract")
    {
        auto compiled = compileArithmetic("-");
        const auto* value = lastStoredValue(*mainFunction(compiled));
        const auto* operation = llvm::dyn_cast<llvm::BinaryOperator>(value);
        REQUIRE(operation != nullptr);
        CHECK(operation->getOpcode() == llvm::Instruction::FSub);
    }

    SECTION("multiply")
    {
        auto compiled = compileArithmetic("*");
        const auto* value = lastStoredValue(*mainFunction(compiled));
        const auto* operation = llvm::dyn_cast<llvm::BinaryOperator>(value);
        REQUIRE(operation != nullptr);
        CHECK(operation->getOpcode() == llvm::Instruction::FMul);
    }

    SECTION("divide")
    {
        auto compiled = compileArithmetic("/");
        const auto* value = lastStoredValue(*mainFunction(compiled));
        const auto* operation = llvm::dyn_cast<llvm::BinaryOperator>(value);
        REQUIRE(operation != nullptr);
        CHECK(operation->getOpcode() == llvm::Instruction::FDiv);
    }

    SECTION("quotient")
    {
        auto compiled = compileArithmetic("\\");
        const auto* value = lastStoredValue(*mainFunction(compiled));
        const auto* call = llvm::dyn_cast<llvm::CallInst>(value);
        REQUIRE(call != nullptr);
        REQUIRE(call->getCalledFunction() != nullptr);
        CHECK(call->getCalledFunction()->getName().contains("trunc"));
    }

    SECTION("modulo")
    {
        auto compiled = compileArithmetic("MOD");
        const auto* value = lastStoredValue(*mainFunction(compiled));
        const auto* operation = llvm::dyn_cast<llvm::BinaryOperator>(value);
        REQUIRE(operation != nullptr);
        CHECK(operation->getOpcode() == llvm::Instruction::FRem);
    }

    SECTION("power")
    {
        auto compiled = compileArithmetic("^");
        const auto* value = lastStoredValue(*mainFunction(compiled));
        const auto* call = llvm::dyn_cast<llvm::CallInst>(value);
        REQUIRE(call != nullptr);
        REQUIRE(call->getCalledFunction() != nullptr);
        CHECK(call->getCalledFunction()->getName().contains("pow"));
    }
}

TEST_CASE("IR code generator lowers unary operators", "[ircodegen][codegen-scalar]")
{
    SECTION("unary plus")
    {
        auto compiled = compileSource(
            "SUB Main\nDIM a AS REAL\nDIM x AS REAL\nLET a = 1\nLET x = +a\nEND SUB\n");
        CHECK(llvm::isa<llvm::LoadInst>(lastStoredValue(*mainFunction(compiled))));
    }

    SECTION("unary minus")
    {
        auto compiled = compileSource(
            "SUB Main\nDIM a AS REAL\nDIM x AS REAL\nLET a = 1\nLET x = -a\nEND SUB\n");
        const auto* operation = llvm::dyn_cast<llvm::UnaryOperator>(
            lastStoredValue(*mainFunction(compiled)));
        REQUIRE(operation != nullptr);
        CHECK(operation->getOpcode() == llvm::Instruction::FNeg);
    }

    SECTION("not")
    {
        auto compiled = compileSource(
            "SUB Main\nDIM flag AS BOOL\nLET flag = NOT flag\nEND SUB\n");
        const auto* operation = llvm::dyn_cast<llvm::BinaryOperator>(
            lastStoredValue(*mainFunction(compiled)));
        REQUIRE(operation != nullptr);
        CHECK(operation->getOpcode() == llvm::Instruction::Xor);
    }
}

TEST_CASE("IR code generator lowers comparison operators", "[ircodegen][codegen-scalar]")
{
    const auto predicate = [](std::string_view source) {
        auto compiled = compileComparison(source);
        const auto* comparison = llvm::dyn_cast<llvm::FCmpInst>(
            lastStoredValue(*mainFunction(compiled)));
        REQUIRE(comparison != nullptr);
        return comparison->getPredicate();
    };

    CHECK(predicate("=") == llvm::CmpInst::FCMP_OEQ);
    CHECK(predicate("<>") == llvm::CmpInst::FCMP_UNE);
    CHECK(predicate("<") == llvm::CmpInst::FCMP_OLT);
    CHECK(predicate("<=") == llvm::CmpInst::FCMP_OLE);
    CHECK(predicate(">") == llvm::CmpInst::FCMP_OGT);
    CHECK(predicate(">=") == llvm::CmpInst::FCMP_OGE);

    auto boolCompiled = compileSource(
        "SUB Main\nDIM a AS BOOL\nDIM flag AS BOOL\nLET flag = a = TRUE\nEND SUB\n");
    const auto* boolComparison = llvm::dyn_cast<llvm::ICmpInst>(
        lastStoredValue(*mainFunction(boolCompiled)));
    REQUIRE(boolComparison != nullptr);
    CHECK(boolComparison->getPredicate() == llvm::CmpInst::ICMP_EQ);
}

TEST_CASE("IR code generator uses branch and PHI for short-circuit logic", "[ircodegen][codegen-scalar]")
{
    const auto checkLogical = [](std::string_view source) {
        auto compiled = compileSource(source);
        const auto* function = mainFunction(compiled);
        REQUIRE(function != nullptr);
        CHECK(function->size() == 5);
        CHECK(llvm::isa<llvm::CondBrInst>((*std::next(function->begin())).getTerminator()));

        const llvm::PHINode* phi = nullptr;
        for( const auto& block : *function )
            for( const auto& instruction : block )
                if( const auto* candidate = llvm::dyn_cast<llvm::PHINode>(&instruction) )
                    phi = candidate;
        REQUIRE(phi != nullptr);
        CHECK(phi->getNumIncomingValues() == 2);
    };

    SECTION("and")
    {
        checkLogical("SUB Main\nDIM flag AS BOOL\nLET flag = TRUE AND FALSE\nEND SUB\n");
    }

    SECTION("or")
    {
        checkLogical("SUB Main\nDIM flag AS BOOL\nLET flag = TRUE OR FALSE\nEND SUB\n");
    }
}

TEST_CASE("IR code generator lowers RETURN with an expression", "[ircodegen][codegen-scalar]")
{
    auto returnStatement = node<Return>(node<Binary>(Operation::Add,
                                            node<Variable>("a", 3), node<Number>(2.0, 3), 3),
        3);
    auto parameter = test::scalarDeclaration<Parameter>("a", ScalarType::Name::Real, 3);
    auto helper = node<Subroutine>("Value", NodeList<Parameter>{std::move(parameter)},
        node<ScalarType>(ScalarType::Name::Real, 3),
        node<Sequence>(NodeList<Statement>{std::move(returnStatement)}, 3), 3);
    const auto helperId = helper->id();
    auto main = node<Subroutine>("Main", NodeList<Parameter>{}, nullptr,
        node<Sequence>(NodeList<Statement>{}, 1), 1);
    auto compiled = compile(
        node<Program>(NodeList<Subroutine>{std::move(helper), std::move(main)}, 1));

    const auto helperSymbol = compiled.model.symbol(helperId);
    REQUIRE(helperSymbol.has_value());
    const auto* function = compiled.module->getFunction(
        "avium.subroutine." + std::to_string(*helperSymbol));
    REQUIRE(function != nullptr);
    const auto stores = storesIn(*std::next(function->begin()));
    REQUIRE(stores.size() == 1);
    CHECK(llvm::isa<llvm::BinaryOperator>(stores.front()->getValueOperand()));
}

TEST_CASE("IR code generator rejects TEXT return type in the scalar phase", "[ircodegen][codegen-scalar]")
{
    auto returnStatement = node<Return>(node<Text>("text", 3), 3);
    auto helper = node<Subroutine>("Helper", NodeList<Parameter>{},
        node<ScalarType>(ScalarType::Name::Text, 3), node<Sequence>(NodeList<Statement>{std::move(returnStatement)}, 3), 3);
    auto main = node<Subroutine>("Main", NodeList<Parameter>{}, nullptr,
        node<Sequence>(NodeList<Statement>{}, 1), 1);
    auto program = node<Program>(NodeList<Subroutine>{std::move(helper), std::move(main)}, 1);
    SymbolTable symbols;
    SemanticModel model;
    Diagnostics diagnostics;
    SemanticContext semanticContext{symbols, model, diagnostics};
    SemanticAnalyzer analyzer{semanticContext};
    REQUIRE(analyzer.analyze(*program));

    llvm::LLVMContext context;
    auto result = IRCodeGen{context, *program, symbols, model}.generate();

    REQUIRE_FALSE(result);
    CHECK(std::get<0>(result.error()) == 3);
    CHECK(std::get<1>(result.error()).find("scalar return types only") != std::string::npos);
}
