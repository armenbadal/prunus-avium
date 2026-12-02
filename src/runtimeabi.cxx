#include "runtimeabi.hxx"

#include <llvm/IR/Attributes.h>
#include <llvm/IR/DataLayout.h>
#include <llvm/IR/DerivedTypes.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>

#include <cassert>
#include <climits>
#include <initializer_list>
#include <string_view>

namespace avium {

namespace {

llvm::Function* declareFunction(llvm::Module& module, std::string_view name,
    llvm::Type* result, std::initializer_list<llvm::Type*> parameters)
{
    auto* type = llvm::FunctionType::get(result, parameters, false);
    if( auto* existing = module.getFunction(name) ) {
        assert(existing->getFunctionType() == type && "runtime declaration type mismatch");
        return existing;
    }
    return llvm::Function::Create(type, llvm::Function::ExternalLinkage, name, module);
}

} // namespace

RuntimeAbi::RuntimeAbi(llvm::Module& module)
    : textType{llvm::StructType::getTypeByName(module.getContext(), "avium.text")}
    , sizeType{module.getDataLayout().getIntPtrType(module.getContext())}
{
    auto& context = module.getContext();
    auto* const voidType = llvm::Type::getVoidTy(context);
    auto* const pointerType = llvm::PointerType::getUnqual(context);
    auto* const boolType = llvm::Type::getInt1Ty(context);
    auto* const boolStorageType = llvm::Type::getInt8Ty(context);
    auto* const intType = llvm::Type::getIntNTy(context, sizeof(int) * CHAR_BIT);
    auto* const uint32Type = llvm::Type::getInt32Ty(context);
    auto* const int32Type = llvm::Type::getInt32Ty(context);
    auto* const realType = llvm::Type::getDoubleTy(context);

    if( textType == nullptr )
        textType = llvm::StructType::create(context, "avium.text");
    if( textType->isOpaque() )
        textType->setBody({pointerType, sizeType, boolStorageType}, false);

    textCreate = declareFunction(module, "avium_text_create", voidType, {pointerType, pointerType, sizeType, uint32Type});
    textCopy = declareFunction(module, "avium_text_copy", voidType, {pointerType, pointerType, uint32Type});
    textCopyAssign = declareFunction(module, "avium_text_copy_assign", voidType, {pointerType, pointerType, uint32Type});
    textDestroy = declareFunction(module, "avium_text_destroy", voidType, {pointerType});
    textMoveAssign = declareFunction(module, "avium_text_move_assign", voidType, {pointerType, pointerType});
    textConcat = declareFunction(module, "avium_text_concat", voidType, {pointerType, pointerType, pointerType, uint32Type});
    textCompare = declareFunction(module, "avium_text_compare", int32Type, {pointerType, pointerType});
    str = declareFunction(module, "avium_str", voidType, {pointerType, realType, uint32Type});
    strBool = declareFunction(module, "avium_str_bool", voidType, {pointerType, boolType, uint32Type});
    num = declareFunction(module, "avium_num", realType, {pointerType, uint32Type});
    textLength = declareFunction(module, "avium_text_length", realType, {pointerType});
    arrayCreate = declareFunction(module, "avium_array_create", pointerType, {intType, realType, uint32Type});
    arrayDestroy = declareFunction(module, "avium_array_destroy", voidType, {pointerType});
    arrayLength = declareFunction(module, "avium_array_length", realType, {pointerType, uint32Type});
    textArrayAt = declareFunction(module, "avium_text_array_at", pointerType, {pointerType, realType, uint32Type});
    realArrayAt = declareFunction(module, "avium_real_array_at", pointerType, {pointerType, realType, uint32Type});
    boolArrayAt = declareFunction(module, "avium_bool_array_at", pointerType, {pointerType, realType, uint32Type});
    print = declareFunction(module, "avium_print", voidType, {pointerType, uint32Type});
    input = declareFunction(module, "avium_input", voidType, {pointerType, uint32Type});

    strBool->addParamAttr(1, llvm::Attribute::ZExt);
}

} // namespace avium
