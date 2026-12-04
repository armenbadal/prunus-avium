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

// Թեստային բացասական դեպքերի համար՝ parse + semantic առանց codegen-ի։
struct Analyzed {
    std::unique_ptr<Program> program;
    SymbolTable symbols;
    SemanticModel model;
};

inline Analyzed analyzeSource(std::string_view source)
{
    std::istringstream input{std::string{source}};
    Scanner scanner{input};
    Diagnostics diagnostics;
    Parser parser{scanner, diagnostics};
    auto program = parser.parse();
    REQUIRE(diagnostics.count() == 0);

    SymbolTable symbols;
    SemanticModel model;
    SemanticContext semanticContext{symbols, model, diagnostics};
    SemanticAnalyzer analyzer{semanticContext};
    REQUIRE(analyzer.analyze(*program));
    return Analyzed{std::move(program), std::move(symbols), std::move(model)};
}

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

inline Subroutine* findSubroutine(Program& program, std::string_view name)
{
    for( const auto& subroutine : program._subroutines )
        if( subroutine->_name == name )
            return subroutine.get();
    return nullptr;
}

inline const llvm::Function* subroutineFunction(const Compiled& compiled, std::string_view name)
{
    const auto symbol = compiled.symbols.lookupSubroutine(name);
    REQUIRE(symbol.has_value());
    const auto* function = compiled.module->getFunction("avium.subroutine." + std::to_string(*symbol));
    REQUIRE(function != nullptr);
    return function;
}

inline std::vector<const llvm::CallInst*> callInstructionsIn(const llvm::BasicBlock& block)
{
    std::vector<const llvm::CallInst*> calls;
    for( const auto& instruction : block )
        if( const auto* call = llvm::dyn_cast<llvm::CallInst>(&instruction) )
            calls.push_back(call);
    return calls;
}

inline std::vector<const llvm::CallInst*> callInstructionsIn(const llvm::Function& function)
{
    std::vector<const llvm::CallInst*> calls;
    for( const auto& block : function )
        for( const auto* call : callInstructionsIn(block) )
            calls.push_back(call);
    return calls;
}

inline std::vector<std::string> callOrderIn(const llvm::BasicBlock& block)
{
    std::vector<std::string> names;
    for( const auto* call : callInstructionsIn(block) )
        if( const auto* callee = call->getCalledFunction() )
            names.push_back(callee->getName().str());
    return names;
}

inline const llvm::CallInst* firstCallTo(const llvm::Function& caller, const llvm::Function& callee)
{
    for( const auto* call : callInstructionsIn(caller) )
        if( call->getCalledFunction() == &callee )
            return call;
    return nullptr;
}

inline const Call* findCall(const Sequence& sequence);

inline const Call* findCall(const Statement& statement)
{
    switch( statement.kind ) {
        case NodeKind::Call:
            return static_cast<const Call*>(&statement);
        case NodeKind::If: {
            const auto& conditional = static_cast<const If&>(statement);
            for( const auto& branch : conditional._branches )
                if( const auto* call = findCall(*branch->_body) )
                    return call;
            return conditional._alternative ? findCall(*conditional._alternative) : nullptr;
        }
        case NodeKind::While:
            return findCall(*static_cast<const While&>(statement)._body);
        case NodeKind::For:
            return findCall(*static_cast<const For&>(statement)._body);
        default:
            return nullptr;
    }
}

inline const Call* findCall(const Sequence& sequence)
{
    for( const auto& statement : sequence._items )
        if( const auto* call = findCall(*statement) )
            return call;
    return nullptr;
}

inline const Call* findCall(const Subroutine& subroutine)
{
    return findCall(*subroutine._body);
}

inline const Call* findCall(const Program& program)
{
    for( const auto& subroutine : program._subroutines )
        if( const auto* call = findCall(*subroutine) )
            return call;
    return nullptr;
}

inline const Apply* findApply(const Expression& expression);

inline const Apply* findApply(const Sequence& sequence);

inline const Apply* findApply(const Statement& statement)
{
    switch( statement.kind ) {
        case NodeKind::Dim: {
            const auto& dim = static_cast<const Dim&>(statement);
            if( !dim._type->isArray() )
                return nullptr;
            const auto& array = static_cast<const ArrayType&>(*dim._type);
            return array._size ? findApply(*array._size) : nullptr;
        }
        case NodeKind::Let: {
            const auto& let = static_cast<const Let&>(statement);
            if( let._index )
                if( const auto* apply = findApply(*let._index) )
                    return apply;
            return findApply(*let._value);
        }
        case NodeKind::If: {
            const auto& conditional = static_cast<const If&>(statement);
            for( const auto& branch : conditional._branches ) {
                if( const auto* apply = findApply(*branch->_condition) )
                    return apply;
                if( const auto* apply = findApply(*branch->_body) )
                    return apply;
            }
            return conditional._alternative ? findApply(*conditional._alternative) : nullptr;
        }
        case NodeKind::While: {
            const auto& loop = static_cast<const While&>(statement);
            if( const auto* apply = findApply(*loop._condition) )
                return apply;
            return findApply(*loop._body);
        }
        case NodeKind::For: {
            const auto& loop = static_cast<const For&>(statement);
            if( const auto* apply = findApply(*loop._begin) )
                return apply;
            if( const auto* apply = findApply(*loop._end) )
                return apply;
            return findApply(*loop._body);
        }
        case NodeKind::Call: {
            const auto& call = static_cast<const Call&>(statement);
            for( const auto& argument : call._arguments )
                if( const auto* apply = findApply(*argument) )
                    return apply;
            return nullptr;
        }
        case NodeKind::Return:
            return findApply(*static_cast<const Return&>(statement)._value);
        default:
            return nullptr;
    }
}

inline const Apply* findApply(const Sequence& sequence)
{
    for( const auto& statement : sequence._items )
        if( const auto* apply = findApply(*statement) )
            return apply;
    return nullptr;
}

inline const Apply* findApply(const Expression& expression)
{
    switch( expression.kind ) {
        case NodeKind::Apply:
            return static_cast<const Apply*>(&expression);
        case NodeKind::Unary:
            return findApply(*static_cast<const Unary&>(expression)._operand);
        case NodeKind::Binary: {
            const auto& binary = static_cast<const Binary&>(expression);
            if( const auto* apply = findApply(*binary._left) )
                return apply;
            return findApply(*binary._right);
        }
        default:
            return nullptr;
    }
}

inline const Apply* findApply(const Subroutine& subroutine)
{
    return findApply(*subroutine._body);
}

inline const Apply* findApply(const Program& program)
{
    for( const auto& subroutine : program._subroutines )
        if( const auto* apply = findApply(*subroutine) )
            return apply;
    return nullptr;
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
