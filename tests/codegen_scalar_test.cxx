#include <catch2/catch_test_macros.hpp>

#include "ircodegen.hxx"
#include "semantic.hxx"
#include "test_ast.hxx"

#include <llvm/IR/Function.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>

#include <cstddef>
#include <string>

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
    std::size_t allocas = 0;
    std::size_t stores = 0;
    for( const auto& instruction : entry ) {
        if( llvm::isa<llvm::AllocaInst>(instruction) )
            ++allocas;
        if( llvm::isa<llvm::StoreInst>(instruction) )
            ++stores;
    }
    CHECK(allocas == 2);
    CHECK(stores == 2);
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
    std::size_t entryAllocas = 0;
    for( const auto& instruction : entry )
        if( llvm::isa<llvm::AllocaInst>(instruction) )
            ++entryAllocas;
    CHECK(entryAllocas == 1);

    auto body = function->begin();
    ++body;
    std::size_t bodyStores = 0;
    for( const auto& instruction : *body )
        if( llvm::isa<llvm::StoreInst>(instruction) )
            ++bodyStores;
    CHECK(bodyStores == 1);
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
