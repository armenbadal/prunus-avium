#include <catch2/catch_test_macros.hpp>

#include "ircodegen.hxx"
#include "semantic.hxx"
#include "test_ast.hxx"

#include <llvm/IR/Constants.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Verifier.h>
#include <llvm/TargetParser/Host.h>

#include <cstddef>
#include <string>

using namespace avium;
using test::NodeList;

TEST_CASE("IR code generator emits an empty Main and a C entry point", "[ircodegen]")
{
    auto main = node<Subroutine>("Main", NodeList<Parameter>{}, nullptr,
        node<Sequence>(NodeList<Statement>{}, 1), 1);
    auto program = node<Program>(NodeList<Subroutine>{std::move(main)}, 1);
    SymbolTable symbols;
    SemanticModel model;
    Diagnostics diagnostics;
    SemanticContext semanticContext{symbols, model, diagnostics};
    SemanticAnalyzer analyzer{semanticContext};
    REQUIRE(analyzer.analyze(*program));

    llvm::LLVMContext context;
    auto generated = IRCodeGen{context, *program, symbols, model}.generate();
    REQUIRE(generated);
    auto module = std::move(*generated);

    REQUIRE(module != nullptr);
    CHECK(module->getTargetTriple().str() == llvm::sys::getDefaultTargetTriple());
    CHECK_FALSE(module->getDataLayout().isDefault());
    CHECK_FALSE(llvm::verifyModule(*module));
    CHECK(module->getFunction("avium_text_create") != nullptr);
    CHECK(module->getFunction("avium_array_create") != nullptr);

    auto* cMain = module->getFunction("main");
    REQUIRE(cMain != nullptr);
    CHECK(cMain->getReturnType()->isIntegerTy(32));
    CHECK(cMain->arg_empty());
    REQUIRE(cMain->size() == 1);

    auto& entry = cMain->getEntryBlock();
    REQUIRE(entry.size() == 2);
    const auto* call = llvm::dyn_cast<llvm::CallInst>(&entry.front());
    REQUIRE(call != nullptr);
    REQUIRE(call->getCalledFunction() != nullptr);
    CHECK(call->getCalledFunction()->getReturnType()->isVoidTy());
    CHECK(call->getCalledFunction()->hasInternalLinkage());
    CHECK(call->arg_empty());

    const auto* result = llvm::dyn_cast<llvm::ReturnInst>(&entry.back());
    REQUIRE(result != nullptr);
    const auto* value = llvm::dyn_cast<llvm::ConstantInt>(result->getReturnValue());
    REQUIRE(value != nullptr);
    CHECK(value->isZero());

    const auto entryPoint = model.entryPoint();
    REQUIRE(entryPoint.has_value());
    const auto* entryFunction = call->getCalledFunction();
    CHECK(entryFunction->getName() == "avium.subroutine." + std::to_string(*entryPoint));
    REQUIRE(entryFunction->size() == 3);
    CHECK(llvm::isa<llvm::UncondBrInst>(entryFunction->getEntryBlock().getTerminator()));
    auto cleanup = entryFunction->begin();
    ++cleanup;
    ++cleanup;
    CHECK(llvm::isa<llvm::ReturnInst>(cleanup->getTerminator()));
}

TEST_CASE("IR code generator declares and emits every subroutine before the C entry point", "[ircodegen]")
{
    auto helper = node<Subroutine>("Helper", NodeList<Parameter>{}, nullptr,
        node<Sequence>(NodeList<Statement>{}, 1), 1);
    const auto helperId = helper->id();
    auto main = node<Subroutine>("Main", NodeList<Parameter>{}, nullptr,
        node<Sequence>(NodeList<Statement>{}, 2), 2);
    auto program = node<Program>(
        NodeList<Subroutine>{std::move(helper), std::move(main)}, 1);
    SymbolTable symbols;
    SemanticModel model;
    Diagnostics diagnostics;
    SemanticContext semanticContext{symbols, model, diagnostics};
    SemanticAnalyzer analyzer{semanticContext};
    REQUIRE(analyzer.analyze(*program));

    const auto helperSymbol = model.symbol(helperId);
    REQUIRE(helperSymbol.has_value());

    llvm::LLVMContext context;
    auto generated = IRCodeGen{context, *program, symbols, model}.generate();
    REQUIRE(generated);
    auto module = std::move(*generated);

    REQUIRE(module != nullptr);
    CHECK_FALSE(llvm::verifyModule(*module));
    const auto* function = module->getFunction(
        "avium.subroutine." + std::to_string(*helperSymbol));
    REQUIRE(function != nullptr);
    REQUIRE(function->size() == 3);
    auto cleanup = function->begin();
    ++cleanup;
    ++cleanup;
    CHECK(llvm::isa<llvm::ReturnInst>(cleanup->getTerminator()));
}

TEST_CASE("IR code generator returns an error for an unsupported AST node", "[ircodegen]")
{
    auto helper = node<Subroutine>("Helper", NodeList<Parameter>{}, nullptr,
        node<Sequence>(NodeList<Statement>{}, 4), 4);
    auto call = node<Call>("Helper", NodeList<Expression>{}, 4);
    auto main = node<Subroutine>("Main", NodeList<Parameter>{}, nullptr,
        node<Sequence>(NodeList<Statement>{std::move(call)}, 1), 1);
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
    CHECK(std::get<0>(result.error()) == 4);
    CHECK(std::get<1>(result.error()) == "IR code generation does not support this AST node");
}
