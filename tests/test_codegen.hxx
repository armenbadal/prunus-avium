#pragma once

#include "ircodegen.hxx"
#include "parser.hxx"
#include "scanner.hxx"
#include "semantic.hxx"

#include <catch2/catch_test_macros.hpp>

#include <llvm/IR/BasicBlock.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>

#include <cstddef>
#include <iterator>
#include <memory>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace avium::test {

// LLVMContext-ը պետք է ապրի module-ից երկար,
// դրա համար այն պահվում է Compiled-ում։
struct Compiled {
    std::unique_ptr<llvm::LLVMContext> context;
    std::unique_ptr<llvm::Module> module;
    std::unique_ptr<Program> program;
    SymbolTable symbols;
    SemanticModel model;
};

inline Compiled compile(Program::Ptr program)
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

inline Compiled compileSource(std::string_view source)
{
    std::istringstream input{std::string{source}};
    Scanner scanner{input};
    Diagnostics diagnostics;
    Parser parser{scanner, diagnostics};
    auto program = parser.parse();
    REQUIRE(diagnostics.count() == 0);
    return compile(std::move(program));
}

inline const llvm::Function* mainFunction(const Compiled& compiled)
{
    const auto entryPoint = compiled.model.entryPoint();
    REQUIRE(entryPoint.has_value());
    return compiled.module->getFunction("avium.subroutine." + std::to_string(*entryPoint));
}

inline std::vector<const llvm::StoreInst*> storesIn(const llvm::BasicBlock& block)
{
    std::vector<const llvm::StoreInst*> stores;
    for( const auto& instruction : block )
        if( const auto* store = llvm::dyn_cast<llvm::StoreInst>(&instruction) )
            stores.push_back(store);
    return stores;
}

inline std::size_t allocasIn(const llvm::BasicBlock& block)
{
    std::size_t allocas = 0;
    for( const auto& instruction : block )
        if( llvm::isa<llvm::AllocaInst>(instruction) )
            ++allocas;
    return allocas;
}

inline std::vector<const llvm::LoadInst*> loadsIn(const llvm::BasicBlock& block)
{
    std::vector<const llvm::LoadInst*> loads;
    for( const auto& instruction : block )
        if( const auto* load = llvm::dyn_cast<llvm::LoadInst>(&instruction) )
            loads.push_back(load);
    return loads;
}

inline const llvm::Value* lastStoredValue(const llvm::Function& function)
{
    REQUIRE(function.size() == 3);
    const auto stores = storesIn(*std::next(function.begin()));
    REQUIRE(!stores.empty());
    return stores.back()->getValueOperand();
}

} // namespace avium::test
