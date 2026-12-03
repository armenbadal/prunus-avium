#include <catch2/catch_test_macros.hpp>

#include "ircodegen.hxx"
#include "semantic.hxx"
#include "test_ast.hxx"

#include <llvm/IR/Constants.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>

#include <cstddef>
#include <iterator>
#include <string>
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
