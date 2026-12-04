#pragma once

#include "ast.hxx"
#include "diagnostics.hxx"
#include "runtimeabi.hxx"
#include "symbols.hxx"

#include <llvm/IR/IRBuilder.h>

#include <cstdint>
#include <expected>
#include <memory>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace llvm {

class AllocaInst;
class BasicBlock;
class Function;
class LLVMContext;
class Module;
class FunctionType;
class Type;
class Value;

} // namespace llvm

namespace avium {

class SemanticModel;
class SymbolTable;
class SubroutineSignature;

class IRCodeGen {
public:
    IRCodeGen(llvm::LLVMContext& context, Program& program, const SymbolTable& symbols, const SemanticModel& model);

    std::expected<std::unique_ptr<llvm::Module>, Error> generate();

private:
    // Փոփոխականի slot-ը, տիպը և ownership-ի դերը։
    struct Storage {
        llvm::AllocaInst* slot{};
        const Type* type{};
        VariableStorage kind{VariableStorage::Local};
        bool destroy{};
        bool borrowedArray{};
    };

    // Արտահայտության արդյունքի տեսակը՝ scalar, TEXT կամ զանգված։
    enum class RValueKind : std::uint8_t {
        Scalar,
        Text,
        Array,
    };

    // Կանչվող ենթածրագրի դերը՝ պրոցեդուրա կամ արժեք վերադարձնող ֆունկցիա։
    enum class CalleeKind : std::uint8_t {
        Procedure,
        Function,
    };

    // Լուծված կանչը՝ LLVM ֆունկցիայով և սիմվոլով։
    struct Callee {
        llvm::Function* function{};
        const SubroutineSymbol* symbol{};
    };

    // Արտահայտության արժեքը՝ LLVM value-ով և ownership դրոշով։
    struct RValue {
        llvm::Value* value{};
        const Type* type{};
        RValueKind kind{RValueKind::Scalar};
        bool owned{};

        // Scalar արժեքը միշտ borrowed է. TEXT-ի owned դրոշը միայն temporary-ի համար է։
        static RValue scalar(llvm::Value* value, const Type* type)
        {
            return RValue{value, type, RValueKind::Scalar, false};
        }

        static RValue text(llvm::Value* value, const Type* type, bool owned)
        {
            return RValue{value, type, RValueKind::Text, owned};
        }

        // Զանգվածի descriptor-ը borrowed է. ownership-ը կառավարվում է DIM/cleanup-ով։
        static RValue array(llvm::Value* value, const Type* type)
        {
            return RValue{value, type, RValueKind::Array, false};
        }

        bool isScalar() const { return kind == RValueKind::Scalar; }

        bool isText() const { return kind == RValueKind::Text; }

        bool isArray() const { return kind == RValueKind::Array; }
    };

    // Մեկ ենթածրագրի block-երը, storage-ը և return վիճակը։
    struct FunctionFrame {
        llvm::Function* function{};
        SymbolId subroutine{UnknownSymbol};
        llvm::BasicBlock* entry{};
        llvm::BasicBlock* body{};
        llvm::BasicBlock* cleanup{};
        std::unordered_map<SymbolId, Storage> storage;
        // Դետերմինիստական initialization/cleanup հերթականության համար։
        std::vector<SymbolId> storageOrder;
        llvm::AllocaInst* returnSlot{};
        llvm::Value* textResult{};
        const ScalarType* returnType{};
    };

    std::expected<void, Error> configureTarget();
    std::expected<void, Error> declareSubroutines();
    std::expected<void, Error> emitSubroutines();
    std::expected<void, Error> emitMainWrapper();

    std::expected<void, Error> emit(Subroutine& node);
    std::expected<void, Error> emit(Sequence& node);
    std::expected<void, Error> emit(Statement& node);
    std::expected<void, Error> emit(Dim& node);
    std::expected<void, Error> emit(Let& node);
    std::expected<void, Error> emit(If& node);
    std::expected<void, Error> emit(While& node);
    std::expected<void, Error> emit(For& node);
    std::expected<void, Error> emit(Call& node);
    std::expected<void, Error> emit(Return& node);

    std::expected<RValue, Error> emit(Expression& node);
    std::expected<RValue, Error> emit(Apply& node);
    std::expected<RValue, Error> emit(Binary& node);
    std::expected<RValue, Error> emitLogical(Binary& node);
    std::expected<RValue, Error> emit(Unary& node);
    std::expected<RValue, Error> emit(Variable& node);
    std::expected<RValue, Error> emit(Text& node);
    std::expected<RValue, Error> emit(Number& node);
    std::expected<RValue, Error> emit(Boolean& node);

    std::expected<void, Error> collectStorage(const Subroutine& subroutine);
    std::expected<void, Error> collectStorage(const Sequence& sequence);
    std::expected<void, Error> collectStorage(const Statement& statement);
    std::expected<void, Error> declareStorage(const Node& node, SymbolId symbol);
    std::expected<void, Error> storeParameters(const Subroutine& subroutine);
    std::expected<void, Error> emitCleanup();

    llvm::AllocaInst* allocaInEntry(llvm::Type* type, std::string_view name);
    Storage* storage(SymbolId symbol);
    bool validSymbolId(SymbolId symbol) const;
    std::expected<Callee, Error> resolveCallee(const Node& node, std::string_view name, CalleeKind kind) const;
    std::expected<std::vector<llvm::Value*>, Error> emitArguments(const Node& node, const std::vector<Expression::Ptr>& arguments, const SubroutineSymbol& symbol);
    std::expected<RValue, Error> defaultValue(const Type& type);
    std::expected<void, Error> storeDefault(const Storage& storage);
    bool currentBlockTerminated() const;

    llvm::BasicBlock* createBlock(std::string_view name);
    std::expected<llvm::Value*, Error> emitScalar(Expression& node, ScalarType::Name expected, std::string_view message);
    std::expected<llvm::Value*, Error> emitCondition(Expression& node);
    std::expected<llvm::Value*, Error> emitReal(Expression& node);
    void branchIfOpen(llvm::BasicBlock* target);
    void markUnreachableIfDead(llvm::BasicBlock* block);

    llvm::FunctionType* createFunctionType(const SubroutineSignature& ss) const;
    llvm::Type* fromCerasusType(const ScalarType& t) const;
    llvm::Type* fromCerasusType(const ArrayType& t) const;

    llvm::LLVMContext& _context;
    Program& _program;
    llvm::IRBuilder<> _builder;
    const SymbolTable& _symbols;
    const SemanticModel& _model;
    // SymbolId → LLVM function քարտեզը՝ forward/recursive կանչերի համար։
    std::unordered_map<SymbolId, llvm::Function*> _functions;
    // Ընթացիկ ենթածրագրի frame-ը. emit-ի ընթացքում ժամանակավոր է։
    std::unique_ptr<FunctionFrame> _frame;

    std::unique_ptr<llvm::Module> _module;
    std::unique_ptr<RuntimeAbi> _runtime;
};

} // namespace avium
