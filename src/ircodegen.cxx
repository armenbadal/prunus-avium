#include "ircodegen.hxx"

#include "ast.hxx"
#include "semantic.hxx"
#include "symbols.hxx"

#include <llvm/IR/BasicBlock.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/DerivedTypes.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Intrinsics.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Verifier.h>
#include <llvm/MC/TargetRegistry.h>
#include <llvm/Support/raw_ostream.h>
#include <llvm/Support/TargetSelect.h>
#include <llvm/Target/TargetMachine.h>
#include <llvm/Target/TargetOptions.h>
#include <llvm/TargetParser/Host.h>
#include <llvm/TargetParser/Triple.h>

#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace avium {

namespace {

std::string subroutineName(SymbolId symbol)
{
    return "avium.subroutine." + std::to_string(symbol);
}

Error unsupportedNode(const Node& node)
{
    return {node.line, "IR code generation does not support this AST node"};
}

} // namespace

IRCodeGen::IRCodeGen(llvm::LLVMContext& context, Program& program, const SymbolTable& symbols, const SemanticModel& model)
    : _context{context}
    , _program{program}
    , _builder{context}
    , _symbols{symbols}
    , _model{model}
{
}

std::expected<std::unique_ptr<llvm::Module>, Error> IRCodeGen::generate()
{
    _module = std::make_unique<llvm::Module>("prunus", _context);
    if( auto result = configureTarget(); !result )
        return std::unexpected(std::move(result.error()));
    _runtime = std::make_unique<RuntimeAbi>(*_module);

    if( auto result = declareSubroutines(); !result ) {
        _builder.ClearInsertionPoint();
        return std::unexpected(std::move(result.error()));
    }
    if( auto result = emitSubroutines(); !result ) {
        _builder.ClearInsertionPoint();
        return std::unexpected(std::move(result.error()));
    }
    if( auto result = emitMainWrapper(); !result ) {
        _builder.ClearInsertionPoint();
        return std::unexpected(std::move(result.error()));
    }
    _builder.ClearInsertionPoint();

    std::string verificationError;
    llvm::raw_string_ostream errorStream{verificationError};
    if( llvm::verifyModule(*_module, &errorStream) ) {
        errorStream.flush();
        return std::unexpected(Error{_program.line, "IR code generation produced an invalid module: " + verificationError});
    }

    return std::move(_module);
}

std::expected<void, Error> IRCodeGen::configureTarget()
{
    if( llvm::InitializeNativeTarget() )
        return std::unexpected(Error{_program.line, "IR code generation could not initialize the native target"});

    const llvm::Triple triple{llvm::sys::getDefaultTargetTriple()};
    std::string targetError;
    const auto* target = llvm::TargetRegistry::lookupTarget(triple, targetError);
    if( target == nullptr )
        return std::unexpected(Error{_program.line, "IR code generation could not find the native target: " + targetError});

    llvm::TargetOptions options;
    std::unique_ptr<llvm::TargetMachine> targetMachine{
        target->createTargetMachine(triple, llvm::sys::getHostCPUName(), "", options, std::nullopt)};
    if( targetMachine == nullptr )
        return std::unexpected(Error{_program.line, "IR code generation could not create the native target machine"});

    _module->setTargetTriple(triple);
    _module->setDataLayout(targetMachine->createDataLayout());
    return {};
}

std::expected<void, Error> IRCodeGen::declareSubroutines()
{
    for( const auto& subroutine : _program._subroutines ) {
        const auto symbolId = _model.symbol(subroutine->id());
        if( !symbolId || !validSymbolId(*symbolId) )
            return std::unexpected(Error{subroutine->line, "IR code generation requires a valid subroutine symbol"});
        const auto* subroutineSymbol = _symbols.subroutine(*symbolId);
        if( subroutineSymbol == nullptr )
            return std::unexpected(Error{subroutine->line, "IR code generation requires a subroutine symbol"});
        if( _functions.contains(*symbolId) )
            return std::unexpected(Error{subroutine->line, "IR code generation encountered a duplicate subroutine symbol"});

        const auto functionType = createFunctionType(subroutineSymbol->signature);
        auto* function = llvm::Function::Create(functionType, llvm::Function::InternalLinkage,
            subroutineName(*symbolId), *_module);
        _functions.emplace(*symbolId, function);
    }
    return {};
}

std::expected<void, Error> IRCodeGen::emitSubroutines()
{
    for( const auto& subroutine : _program._subroutines )
        if( auto result = emit(*subroutine); !result )
            return std::unexpected(std::move(result.error()));
    return {};
}

std::expected<void, Error> IRCodeGen::emitMainWrapper()
{
    const auto entryPoint = _model.entryPoint();
    if( !entryPoint )
        return std::unexpected(Error{_program.line, "IR code generation requires an entry point"});
    const auto entry = _functions.find(*entryPoint);
    if( entry == _functions.end() )
        return std::unexpected(Error{_program.line, "IR code generation did not declare the entry-point function"});

    const auto mainType = llvm::FunctionType::get(llvm::Type::getInt32Ty(_context), false);
    auto* main = llvm::Function::Create(mainType, llvm::Function::ExternalLinkage, "main", *_module);
    auto* mainEntry = llvm::BasicBlock::Create(_context, "entry", main);
    _builder.SetInsertPoint(mainEntry);
    _builder.CreateCall(entry->second);
    _builder.CreateRet(_builder.getInt32(0));
    return {};
}

// Ենթածրագիրը ստանում է entry/body/cleanup block-եր և frame։
// Պարամետրերն ու local-ները պահվում են entry-ում, ապա կատարվում է body-ն։
std::expected<void, Error> IRCodeGen::emit(Subroutine& subroutine)
{
    const auto symbolId = _model.symbol(subroutine.id());
    if( !symbolId )
        return std::unexpected(Error{subroutine.line, "IR code generation requires a subroutine symbol"});
    const auto function = _functions.find(*symbolId);
    if( function == _functions.end() )
        return std::unexpected(Error{subroutine.line, "IR code generation requires a declared function"});

    _frame = std::make_unique<FunctionFrame>();
    _frame->function = function->second;
    _frame->subroutine = *symbolId;
    _frame->returnType = subroutine._returnType.get();
    if( _frame->returnType != nullptr && _frame->returnType->_name == ScalarType::Name::Text ) {
        _frame.reset();
        return std::unexpected(Error{subroutine.line, "IR code generation currently supports scalar return types only"});
    }

    _frame->entry = llvm::BasicBlock::Create(_context, "entry", _frame->function);
    _frame->body = llvm::BasicBlock::Create(_context, "body", _frame->function);
    _frame->cleanup = llvm::BasicBlock::Create(_context, "cleanup", _frame->function);

    const auto fail = [this](Error error) -> std::expected<void, Error> {
        _frame.reset();
        return std::unexpected(std::move(error));
    };

    _builder.SetInsertPoint(_frame->entry);
    if( auto result = collectStorage(subroutine); !result )
        return fail(std::move(result.error()));
    if( auto result = storeParameters(subroutine); !result )
        return fail(std::move(result.error()));

    // Entry-ի default-ը ապահովում է, որ slot-ը միշտ ունի արժեք․ DIM-ը յուրաքանչյուր կատարման ժամանակ կրկին reset է անում։
    for( const auto symbol : _frame->storageOrder ) {
        auto& storage = _frame->storage.at(symbol);
        if( storage.kind != VariableStorage::Parameter )
            if( auto result = storeDefault(storage); !result )
                return fail(std::move(result.error()));
    }

    if( _frame->returnType != nullptr ) {
        _frame->returnSlot = allocaInEntry(fromCerasusType(*_frame->returnType), "return.slot");
        Storage returnStorage;
        returnStorage.slot = _frame->returnSlot;
        returnStorage.type = _frame->returnType;
        returnStorage.kind = VariableStorage::Local;
        if( auto result = storeDefault(returnStorage); !result )
            return fail(std::move(result.error()));
    }

    _builder.CreateBr(_frame->body);
    _builder.SetInsertPoint(_frame->body);
    if( auto result = emit(*subroutine._body); !result )
        return fail(std::move(result.error()));

    if( !currentBlockTerminated() )
        _builder.CreateBr(_frame->cleanup);
    if( auto result = emitCleanup(); !result )
        return fail(std::move(result.error()));

    _frame.reset();
    return {};
}

// Terminator-ից հետո հրամաններ չեն գեներացվում։
std::expected<void, Error> IRCodeGen::emit(Sequence& sequence)
{
    for( const auto& statement : sequence._items ) {
        if( currentBlockTerminated() )
            break;
        if( auto result = emit(*statement); !result )
            return result;
    }
    return {};
}

std::expected<void, Error> IRCodeGen::emit(Statement& statement)
{
    switch( statement.kind ) {
        case NodeKind::Dim:
            return emit(static_cast<Dim&>(statement));
        case NodeKind::Let:
            return emit(static_cast<Let&>(statement));
        case NodeKind::If:
            return emit(static_cast<If&>(statement));
        case NodeKind::While:
            return emit(static_cast<While&>(statement));
        case NodeKind::For:
            return emit(static_cast<For&>(statement));
        case NodeKind::Call:
            return emit(static_cast<Call&>(statement));
        case NodeKind::Return:
            return emit(static_cast<Return&>(statement));
        default:
            std::unreachable();
    }
}

// Scalar DIM-ը վերականգնում է default արժեքը՝ անկախ entry-ի initialization-ից։
std::expected<void, Error> IRCodeGen::emit(Dim& node)
{
    const auto symbolId = _model.symbol(node.id());
    if( !symbolId )
        return std::unexpected(Error{node.line, "IR code generation requires a declaration symbol"});
    auto* storage = this->storage(*symbolId);
    if( storage == nullptr )
        return std::unexpected(Error{node.line, "IR code generation requires declaration storage"});
    if( storage->type->isArray() || storage->type->base()._name == ScalarType::Name::Text )
        return std::unexpected(Error{node.line, "IR code generation currently supports scalar declarations only"});
    return storeDefault(*storage);
}

// LET-ը scalar արժեքը գրում է արդեն հատկացված slot-ում։
std::expected<void, Error> IRCodeGen::emit(Let& node)
{
    if( node._index )
        return std::unexpected(Error{node.line, "IR code generation does not support indexed assignment yet"});
    const auto symbolId = _model.symbol(node._variable->id());
    if( !symbolId )
        return std::unexpected(Error{node.line, "IR code generation requires an assignment target"});
    auto* storage = this->storage(*symbolId);
    if( storage == nullptr )
        return std::unexpected(Error{node.line, "IR code generation requires assignment storage"});
    if( storage->type->isArray() || storage->type->base()._name == ScalarType::Name::Text )
        return std::unexpected(Error{node.line, "IR code generation currently supports scalar assignment only"});

    auto value = emit(*node._value);
    if( !value )
        return std::unexpected(std::move(value.error()));
    if( !value->isScalar() || !(*value->type == *storage->type) )
        return std::unexpected(Error{node.line, "IR code generation requires a matching scalar value"});

    _builder.CreateStore(value->value, storage->slot);
    return {};
}

// IF-ը կառուցում է condition/then/next/merge block-երի շղթա։
std::expected<void, Error> IRCodeGen::emit(If& node)
{
    if( node._branches.empty() )
        return std::unexpected(Error{node.line, "IR code generation requires at least one IF branch"});

    auto* merge = createBlock("if.merge");
    auto* condition = createBlock("if.cond");
    branchIfOpen(condition);

    llvm::BasicBlock* alternative = nullptr;
    for( std::size_t i = 0; i < node._branches.size(); ++i ) {
        const auto& branch = *node._branches[i];
        _builder.SetInsertPoint(condition);
        auto value = emitCondition(*branch._condition);
        if( !value )
            return std::unexpected(std::move(value.error()));

        auto* body = createBlock("if.then");
        llvm::BasicBlock* falseTarget = nullptr;
        if( i + 1 < node._branches.size() ) {
            falseTarget = createBlock("if.cond");
        }
        else if( node._alternative ) {
            alternative = createBlock("if.else");
            falseTarget = alternative;
        }
        else {
            falseTarget = merge;
        }

        _builder.CreateCondBr(*value, body, falseTarget);
        _builder.SetInsertPoint(body);
        if( auto result = emit(*branch._body); !result )
            return result;
        branchIfOpen(merge);

        condition = falseTarget;
    }

    if( alternative != nullptr ) {
        _builder.SetInsertPoint(alternative);
        if( auto result = emit(*node._alternative); !result )
            return result;
        branchIfOpen(merge);
    }

    _builder.SetInsertPoint(merge);
    markUnreachableIfDead(merge);
    return {};
}

// WHILE-ը պահում է condition-ը loop header-ում և վերահաշվարկում ամեն իտերացիայում։
std::expected<void, Error> IRCodeGen::emit(While& node)
{
    auto* condition = createBlock("while.cond");
    auto* body = createBlock("while.body");
    auto* exit = createBlock("while.exit");
    branchIfOpen(condition);

    _builder.SetInsertPoint(condition);
    auto value = emitCondition(*node._condition);
    if( !value )
        return std::unexpected(std::move(value.error()));
    _builder.CreateCondBr(*value, body, exit);

    _builder.SetInsertPoint(body);
    if( auto result = emit(*node._body); !result )
        return result;
    branchIfOpen(condition);

    _builder.SetInsertPoint(exit);
    return {};
}

// FOR-ը պահում է counter-ը slot-ում և increment-ը ստեղծում է միայն անհրաժեշտության դեպքում։
std::expected<void, Error> IRCodeGen::emit(For& node)
{
    if( node._parameter == nullptr || node._begin == nullptr || node._end == nullptr || node._step == nullptr )
        return std::unexpected(Error{node.line, "IR code generation requires complete FOR bounds"});

    const auto symbolId = _model.symbol(node._parameter->id());
    if( !symbolId )
        return std::unexpected(Error{node._parameter->line, "IR code generation requires a FOR counter symbol"});
    auto* counter = storage(*symbolId);
    if( counter == nullptr )
        return std::unexpected(Error{node._parameter->line, "IR code generation requires FOR counter storage"});
    if( counter->type->isArray() || counter->type->base()._name != ScalarType::Name::Real )
        return std::unexpected(Error{node._parameter->line, "IR code generation requires a REAL FOR counter"});

    auto begin = emitReal(*node._begin);
    if( !begin )
        return std::unexpected(std::move(begin.error()));
    auto end = emitReal(*node._end);
    if( !end )
        return std::unexpected(std::move(end.error()));

    const double stepValue = node._step->_value;
    auto* valueType = fromCerasusType(counter->type->base());
    auto* step = llvm::ConstantFP::get(valueType, stepValue);
    const bool ascending = stepValue > 0.0;

    _builder.CreateStore(*begin, counter->slot);

    auto* condition = createBlock("for.cond");
    auto* body = createBlock("for.body");
    auto* exit = createBlock("for.exit");
    branchIfOpen(condition);

    _builder.SetInsertPoint(condition);
    auto* current = _builder.CreateLoad(valueType, counter->slot, "for.counter");
    auto* predicate = ascending
        ? _builder.CreateFCmpOLE(current, *end, "for.condition")
        : _builder.CreateFCmpOGE(current, *end, "for.condition");
    _builder.CreateCondBr(predicate, body, exit);

    _builder.SetInsertPoint(body);
    if( auto result = emit(*node._body); !result )
        return result;

    if( !currentBlockTerminated() ) {
        auto* increment = createBlock("for.inc");
        _builder.CreateBr(increment);
        _builder.SetInsertPoint(increment);
        auto* nextValue = _builder.CreateLoad(valueType, counter->slot, "for.counter");
        auto* next = _builder.CreateFAdd(nextValue, step, "for.next");
        _builder.CreateStore(next, counter->slot);
        _builder.CreateBr(condition);
    }

    _builder.SetInsertPoint(exit);
    return {};
}

// CALL-ը գեներացնում է procedure call՝ արգումենտները ձախից աջ հաշվարկելով։
std::expected<void, Error> IRCodeGen::emit(Call& node)
{
    auto callee = resolveCallee(node, node._callee, CalleeKind::Procedure);
    if( !callee )
        return std::unexpected(std::move(callee.error()));

    auto arguments = emitArguments(node, node._arguments, *callee->symbol);
    if( !arguments )
        return std::unexpected(std::move(arguments.error()));

    _builder.CreateCall(callee->function, *arguments);
    return {};
}

// RETURN-ը գրում է return slot-ում և անցնում cleanup։
std::expected<void, Error> IRCodeGen::emit(Return& node)
{
    if( _frame == nullptr || _frame->returnType == nullptr || _frame->returnSlot == nullptr )
        return std::unexpected(Error{node.line, "IR code generation requires a scalar function return slot"});

    auto value = emit(*node._value);
    if( !value )
        return std::unexpected(std::move(value.error()));
    if( !value->isScalar() || !(*value->type == *_frame->returnType) )
        return std::unexpected(Error{node.line, "IR code generation requires a matching scalar return value"});

    _builder.CreateStore(value->value, _frame->returnSlot);
    _builder.CreateBr(_frame->cleanup);
    return {};
}

std::expected<IRCodeGen::RValue, Error> IRCodeGen::emit(Expression& expression)
{
    switch( expression.kind ) {
        case NodeKind::Apply:
            return emit(static_cast<Apply&>(expression));
        case NodeKind::Binary:
            return emit(static_cast<Binary&>(expression));
        case NodeKind::Unary:
            return emit(static_cast<Unary&>(expression));
        case NodeKind::Variable:
            return emit(static_cast<Variable&>(expression));
        case NodeKind::Text:
            return emit(static_cast<Text&>(expression));
        case NodeKind::Number:
            return emit(static_cast<Number&>(expression));
        case NodeKind::Boolean:
            return emit(static_cast<Boolean&>(expression));
        default:
            std::unreachable();
    }
}

std::expected<IRCodeGen::RValue, Error> IRCodeGen::emit(Apply& node)
{
    return std::unexpected(unsupportedNode(node));
}

// Թվաբանություն, համեմատություն և կարճ հաշվարկման տրամաբանություն։
std::expected<IRCodeGen::RValue, Error> IRCodeGen::emit(Binary& node)
{
    if( node._operation == Operation::And || node._operation == Operation::Or )
        return emitLogical(node);

    const auto* resultType = _model.type(node.id());
    if( resultType == nullptr )
        return std::unexpected(Error{node.line, "IR code generation requires a binary result type"});

    auto left = emit(*node._left);
    if( !left )
        return std::unexpected(std::move(left.error()));
    auto right = emit(*node._right);
    if( !right )
        return std::unexpected(std::move(right.error()));
    if( !left->isScalar() || !right->isScalar() || !(*left->type == *right->type) )
        return std::unexpected(Error{node.line, "IR code generation requires matching scalar operands"});

    const auto name = node._operation == Operation::Add ? "add"
        : node._operation == Operation::Sub             ? "sub"
        : node._operation == Operation::Mul             ? "mul"
        : node._operation == Operation::Div             ? "div"
        : node._operation == Operation::Quot            ? "quot"
        : node._operation == Operation::Mod             ? "mod"
        : node._operation == Operation::Pow             ? "pow"
        : node._operation == Operation::Eq              ? "eq"
        : node._operation == Operation::Ne              ? "ne"
        : node._operation == Operation::Gt              ? "gt"
        : node._operation == Operation::Ge              ? "ge"
        : node._operation == Operation::Lt              ? "lt"
                                                        : "le";

    switch( node._operation ) {
        case Operation::Add:
            return RValue::scalar(_builder.CreateFAdd(left->value, right->value, name), resultType);
        case Operation::Sub:
            return RValue::scalar(_builder.CreateFSub(left->value, right->value, name), resultType);
        case Operation::Mul:
            return RValue::scalar(_builder.CreateFMul(left->value, right->value, name), resultType);
        case Operation::Div:
            return RValue::scalar(_builder.CreateFDiv(left->value, right->value, name), resultType);
        case Operation::Quot: {
            auto* quotient = _builder.CreateFDiv(left->value, right->value, "quotient");
            auto* function = llvm::Intrinsic::getOrInsertDeclaration(_module.get(),
                llvm::Intrinsic::trunc, {llvm::Type::getDoubleTy(_context)});
            return RValue::scalar(_builder.CreateCall(function, {quotient}, name), resultType);
        }
        case Operation::Mod:
            return RValue::scalar(_builder.CreateFRem(left->value, right->value, name), resultType);
        case Operation::Pow: {
            auto* function = llvm::Intrinsic::getOrInsertDeclaration(_module.get(),
                llvm::Intrinsic::pow, {llvm::Type::getDoubleTy(_context)});
            return RValue::scalar(_builder.CreateCall(function, {left->value, right->value}, name), resultType);
        }
        case Operation::Eq:
        case Operation::Ne:
        case Operation::Gt:
        case Operation::Ge:
        case Operation::Lt:
        case Operation::Le:
            break;
        case Operation::Conc:
        case Operation::Index:
            return std::unexpected(Error{node.line, "IR code generation does not support this operator yet"});
        case Operation::And:
        case Operation::Or:
            std::unreachable();
        case Operation::Not:
        case Operation::None:
            std::unreachable();
    }

    const auto& base = left->type->base();
    if( base._name == ScalarType::Name::Text )
        return std::unexpected(Error{node.line, "IR code generation does not support TEXT comparison yet"});
    if( base._name == ScalarType::Name::Bool ) {
        if( node._operation != Operation::Eq && node._operation != Operation::Ne )
            return std::unexpected(Error{node.line, "IR code generation supports only BOOL equality"});
        auto* value = node._operation == Operation::Eq
            ? _builder.CreateICmpEQ(left->value, right->value, name)
            : _builder.CreateICmpNE(left->value, right->value, name);
        return RValue::scalar(value, resultType);
    }

    auto* value = [&]() -> llvm::Value* {
        switch( node._operation ) {
            case Operation::Eq:
                return _builder.CreateFCmpOEQ(left->value, right->value, name);
            case Operation::Ne:
                return _builder.CreateFCmpUNE(left->value, right->value, name);
            case Operation::Gt:
                return _builder.CreateFCmpOGT(left->value, right->value, name);
            case Operation::Ge:
                return _builder.CreateFCmpOGE(left->value, right->value, name);
            case Operation::Lt:
                return _builder.CreateFCmpOLT(left->value, right->value, name);
            case Operation::Le:
                return _builder.CreateFCmpOLE(left->value, right->value, name);
            default:
                std::unreachable();
        }
    }();
    return RValue::scalar(value, resultType);
}

// AND/OR-ը՝ branch + PHI, որպեսզի աջ կողմը չհաշվարկվի։
std::expected<IRCodeGen::RValue, Error> IRCodeGen::emitLogical(Binary& node)
{
    const auto* resultType = _model.type(node.id());
    if( resultType == nullptr )
        return std::unexpected(Error{node.line, "IR code generation requires a logical result type"});

    auto left = emit(*node._left);
    if( !left )
        return std::unexpected(std::move(left.error()));
    if( !left->isScalar() || left->type->base()._name != ScalarType::Name::Bool )
        return std::unexpected(Error{node.line, "IR code generation requires a BOOL logical operand"});

    auto* lhsBlock = _builder.GetInsertBlock();
    auto* rhsBlock = llvm::BasicBlock::Create(_context, "logic.rhs", _frame->function);
    auto* mergeBlock = llvm::BasicBlock::Create(_context, "logic.merge", _frame->function);
    const bool isAnd = node._operation == Operation::And;
    if( isAnd )
        _builder.CreateCondBr(left->value, rhsBlock, mergeBlock);
    else
        _builder.CreateCondBr(left->value, mergeBlock, rhsBlock);

    _builder.SetInsertPoint(rhsBlock);
    auto right = emit(*node._right);
    if( !right )
        return std::unexpected(std::move(right.error()));
    if( !right->isScalar() || right->type->base()._name != ScalarType::Name::Bool )
        return std::unexpected(Error{node.line, "IR code generation requires a BOOL logical operand"});
    if( !currentBlockTerminated() )
        _builder.CreateBr(mergeBlock);
    auto* rhsEnd = _builder.GetInsertBlock();

    _builder.SetInsertPoint(mergeBlock);
    auto* phi = _builder.CreatePHI(llvm::Type::getInt1Ty(_context), 2, isAnd ? "and" : "or");
    phi->addIncoming(isAnd ? _builder.getFalse() : _builder.getTrue(), lhsBlock);
    phi->addIncoming(right->value, rhsEnd);
    return RValue::scalar(phi, resultType);
}

// Scalar ունար գործողություններ՝ +, - և NOT։
std::expected<IRCodeGen::RValue, Error> IRCodeGen::emit(Unary& node)
{
    auto operand = emit(*node._operand);
    if( !operand )
        return std::unexpected(std::move(operand.error()));
    if( !operand->isScalar() )
        return std::unexpected(Error{node.line, "IR code generation requires a scalar unary operand"});

    const auto* resultType = _model.type(node.id());
    if( resultType == nullptr )
        return std::unexpected(Error{node.line, "IR code generation requires a unary result type"});

    switch( node._operation ) {
        case Operation::Add:
            return RValue::scalar(operand->value, resultType);
        case Operation::Sub:
            if( operand->type->base()._name != ScalarType::Name::Real )
                return std::unexpected(Error{node.line, "IR code generation requires a REAL unary operand"});
            return RValue::scalar(_builder.CreateFNeg(operand->value, "neg"), resultType);
        case Operation::Not:
            if( operand->type->base()._name != ScalarType::Name::Bool )
                return std::unexpected(Error{node.line, "IR code generation requires a BOOL unary operand"});
            return RValue::scalar(_builder.CreateXor(operand->value, _builder.getTrue(), "not"), resultType);
        default:
            std::unreachable();
    }
}

// Փոփոխականը կարդացվում է իր scalar storage-ից։
std::expected<IRCodeGen::RValue, Error> IRCodeGen::emit(Variable& node)
{
    const auto symbolId = _model.symbol(node.id());
    if( !symbolId )
        return std::unexpected(Error{node.line, "IR code generation requires a variable symbol"});
    auto* storage = this->storage(*symbolId);
    if( storage == nullptr )
        return std::unexpected(Error{node.line, "IR code generation requires variable storage"});
    if( storage->type->isArray() || storage->type->base()._name == ScalarType::Name::Text )
        return std::unexpected(Error{node.line, "IR code generation currently supports scalar variables only"});

    auto* value = _builder.CreateLoad(fromCerasusType(storage->type->base()), storage->slot, node._name);
    return RValue::scalar(value, storage->type);
}

std::expected<IRCodeGen::RValue, Error> IRCodeGen::emit(Text& node)
{
    return std::unexpected(unsupportedNode(node));
}

// Literal scalar արժեքներ՝ REAL և BOOL։
std::expected<IRCodeGen::RValue, Error> IRCodeGen::emit(Number& node)
{
    const auto* type = _model.type(node.id());
    if( type == nullptr )
        return std::unexpected(Error{node.line, "IR code generation requires a literal type"});
    return RValue::scalar(llvm::ConstantFP::get(llvm::Type::getDoubleTy(_context), node._value), type);
}

std::expected<IRCodeGen::RValue, Error> IRCodeGen::emit(Boolean& node)
{
    const auto* type = _model.type(node.id());
    if( type == nullptr )
        return std::unexpected(Error{node.line, "IR code generation requires a literal type"});
    return RValue::scalar(llvm::ConstantInt::getBool(_context, node._value), type);
}

// Հավաքում է ենթածրագրի պարամետրերն ու local storage-ը։
// Այս փուլում ստեղծվում են միայն scalar slot-եր։
std::expected<void, Error> IRCodeGen::collectStorage(const Subroutine& subroutine)
{
    for( const auto& parameter : subroutine._parameters ) {
        const auto symbolId = _model.symbol(parameter->id());
        if( !symbolId )
            return std::unexpected(Error{parameter->line, "IR code generation requires a parameter symbol"});
        if( auto result = declareStorage(*parameter, *symbolId); !result )
            return result;
    }
    return collectStorage(*subroutine._body);
}

std::expected<void, Error> IRCodeGen::collectStorage(const Sequence& sequence)
{
    for( const auto& statement : sequence._items )
        if( auto result = collectStorage(*statement); !result )
            return result;
    return {};
}

std::expected<void, Error> IRCodeGen::collectStorage(const Statement& statement)
{
    switch( statement.kind ) {
        case NodeKind::Dim: {
            const auto& dim = static_cast<const Dim&>(statement);
            const auto symbolId = _model.symbol(dim.id());
            if( !symbolId )
                return std::unexpected(Error{dim.line, "IR code generation requires a declaration symbol"});
            return declareStorage(dim, *symbolId);
        }
        case NodeKind::If: {
            const auto& conditional = static_cast<const If&>(statement);
            for( const auto& branch : conditional._branches )
                if( auto result = collectStorage(*branch->_body); !result )
                    return result;
            if( conditional._alternative )
                return collectStorage(*conditional._alternative);
            return {};
        }
        case NodeKind::While:
            return collectStorage(*static_cast<const While&>(statement)._body);
        case NodeKind::For: {
            const auto& loop = static_cast<const For&>(statement);
            const auto symbolId = _model.symbol(loop._parameter->id());
            if( !symbolId )
                return std::unexpected(Error{loop._parameter->line, "IR code generation requires a FOR counter symbol"});
            if( auto result = declareStorage(*loop._parameter, *symbolId); !result )
                return result;
            return collectStorage(*loop._body);
        }
        default:
            return {};
    }
}

// Ստեղծում է scalar slot-ը և կապում SymbolId-ին. կրկնվողը բաց է թողնվում։
std::expected<void, Error> IRCodeGen::declareStorage(const Node& node, SymbolId symbol)
{
    if( _frame->storage.contains(symbol) )
        return {};
    if( !validSymbolId(symbol) )
        return std::unexpected(Error{node.line, "IR code generation requires a valid variable symbol"});
    const auto* variable = _symbols.variable(symbol);
    if( variable == nullptr )
        return std::unexpected(Error{node.line, "IR code generation requires a variable symbol"});
    if( variable->type->isArray() || variable->type->base()._name == ScalarType::Name::Text )
        return std::unexpected(Error{node.line, "IR code generation currently supports scalar storage only"});

    auto* slot = allocaInEntry(fromCerasusType(variable->type->base()), variable->name);
    const auto [entry, inserted] = _frame->storage.emplace(symbol, Storage{slot, variable->type, variable->storage, false, false});
    (void)entry;
    if( inserted )
        _frame->storageOrder.push_back(symbol);
    return {};
}

// Scalar պարամետրերը պահվում են entry-ում՝ ըստ ֆունկցիայի արգումենտների։
std::expected<void, Error> IRCodeGen::storeParameters(const Subroutine& subroutine)
{
    if( subroutine._parameters.size() != _frame->function->arg_size() )
        return std::unexpected(Error{subroutine.line, "IR code generation requires a matching number of parameters"});

    for( std::size_t i = 0; i < subroutine._parameters.size(); ++i ) {
        const auto& parameter = *subroutine._parameters[i];
        const auto symbolId = _model.symbol(parameter.id());
        if( !symbolId || !validSymbolId(*symbolId) )
            return std::unexpected(Error{parameter.line, "IR code generation requires a valid parameter symbol"});
        auto storage = _frame->storage.find(*symbolId);
        if( storage == _frame->storage.end() )
            return std::unexpected(Error{parameter.line, "IR code generation requires parameter storage"});
        if( storage->second.type == nullptr || storage->second.type->isArray() || storage->second.type->base()._name == ScalarType::Name::Text )
            return std::unexpected(Error{parameter.line, "IR code generation supports only scalar parameters in this phase"});

        auto* argument = _frame->function->getArg(static_cast<unsigned>(i));
        if( argument->getType() != fromCerasusType(storage->second.type->base()) )
            return std::unexpected(Error{parameter.line, "IR code generation requires a matching parameter type"});
        _builder.CreateStore(argument, storage->second.slot);
    }
    return {};
}

// Cleanup-ից հետո կատարվում է միակ վերջնական ret-ը։
std::expected<void, Error> IRCodeGen::emitCleanup()
{
    _builder.SetInsertPoint(_frame->cleanup);
    if( _frame->returnType != nullptr ) {
        auto* value = _builder.CreateLoad(fromCerasusType(*_frame->returnType), _frame->returnSlot, "return.value");
        _builder.CreateRet(value);
    }
    else {
        _builder.CreateRetVoid();
    }
    return {};
}

// Բոլոր slot-երը հատկացվում են entry block-ում՝ անկախ ընթացիկ insertion point-ից։
llvm::AllocaInst* IRCodeGen::allocaInEntry(llvm::Type* type, std::string_view name)
{
    auto* block = _builder.GetInsertBlock();
    const auto point = _builder.GetInsertPoint();
    _builder.SetInsertPoint(_frame->entry, _frame->entry->getFirstInsertionPt());
    auto* alloca = _builder.CreateAlloca(type, nullptr, name);
    if( block == nullptr )
        _builder.ClearInsertionPoint();
    else
        _builder.SetInsertPoint(block, point);
    return alloca;
}

IRCodeGen::Storage* IRCodeGen::storage(SymbolId symbol)
{
    const auto entry = _frame->storage.find(symbol);
    return entry == _frame->storage.end() ? nullptr : &entry->second;
}

// Անվավեր ID-ն SymbolTable-ում exception է առաջացնում, ուստի այն նախապես մերժվում է։
bool IRCodeGen::validSymbolId(SymbolId symbol) const
{
    return symbol != UnknownSymbol && symbol <= _symbols.size();
}

// Կանչվողը որոշվում է միայն SemanticModel-ի SymbolId-ով, ոչ անունով։
std::expected<IRCodeGen::Callee, Error> IRCodeGen::resolveCallee(const Node& node, std::string_view name, CalleeKind kind) const
{
    const auto symbolId = _model.symbol(node.id());
    if( !symbolId || !validSymbolId(*symbolId) )
        return std::unexpected(Error{node.line, "IR code generation requires a valid callee binding for '" + std::string{name} + "'"});

    const auto* symbol = _symbols.subroutine(*symbolId);
    if( symbol == nullptr )
        return std::unexpected(Error{node.line, "IR code generation requires a subroutine callee for '" + std::string{name} + "'"});
    if( symbol->builtin )
        return std::unexpected(Error{node.line, "IR code generation does not implement built-in subroutine calls yet"});

    const auto function = _functions.find(*symbolId);
    if( function == _functions.end() )
        return std::unexpected(Error{node.line, "IR code generation did not declare the callee function for '" + std::string{name} + "'"});

    const auto returnsValue = symbol->signature.returnType != nullptr;
    if( kind == CalleeKind::Procedure && returnsValue )
        return std::unexpected(Error{node.line, "IR code generation requires a procedure callee"});
    if( kind == CalleeKind::Function && !returnsValue )
        return std::unexpected(Error{node.line, "IR code generation requires a function callee"});
    if( returnsValue && symbol->signature.returnType->_name == ScalarType::Name::Text )
        return std::unexpected(Error{node.line, "IR code generation does not support TEXT-returning calls yet"});

    for( const auto* parameter : symbol->signature.parameters ) {
        if( parameter == nullptr )
            return std::unexpected(Error{node.line, "IR code generation requires complete callee parameters"});
        if( parameter->isArray() || parameter->base()._name == ScalarType::Name::Text )
            return std::unexpected(Error{node.line, "IR code generation supports only scalar call parameters in this phase"});
    }

    if( function->second->getFunctionType() != createFunctionType(symbol->signature) )
        return std::unexpected(Error{node.line, "IR code generation found a mismatched callee signature"});

    return Callee{function->second, symbol};
}

// Արգումենտները գնահատվում են ցիկլով՝ ձախից աջ, իսկ call-ը ստեղծվում է ավելի ուշ։
std::expected<std::vector<llvm::Value*>, Error> IRCodeGen::emitArguments(const Node& node, const std::vector<Expression::Ptr>& arguments, const SubroutineSymbol& symbol)
{
    const auto& parameters = symbol.signature.parameters;
    if( arguments.size() != parameters.size() )
        return std::unexpected(Error{node.line, "IR code generation requires a matching number of call arguments"});

    std::vector<llvm::Value*> values;
    values.reserve(parameters.size());
    for( std::size_t i = 0; i < parameters.size(); ++i ) {
        const auto* parameter = parameters[i];
        if( parameter == nullptr )
            return std::unexpected(Error{node.line, "IR code generation requires complete call parameters"});

        auto value = emit(*arguments[i]);
        if( !value )
            return std::unexpected(std::move(value.error()));
        if( !value->isScalar() || !(*value->type == *parameter) )
            return std::unexpected(Error{arguments[i]->line, "IR code generation requires a matching scalar call argument"});
        values.push_back(value->value);
    }
    return values;
}

// Scalar default-ները կենտրոնացված են այստեղ. TEXT/Array-ը կմիանան 4/5 փուլերում։
std::expected<IRCodeGen::RValue, Error> IRCodeGen::defaultValue(const Type& type)
{
    if( type.isArray() )
        return std::unexpected(Error{type.line, "IR code generation does not support array defaults in this phase"});

    switch( type.base()._name ) {
        case ScalarType::Name::Real:
            return RValue::scalar(llvm::ConstantFP::get(llvm::Type::getDoubleTy(_context), 0.0), &type);
        case ScalarType::Name::Bool:
            return RValue::scalar(llvm::ConstantInt::getFalse(_context), &type);
        case ScalarType::Name::Text:
            return std::unexpected(Error{type.line, "IR code generation does not support TEXT defaults in this phase"});
    }

    std::unreachable();
}

std::expected<void, Error> IRCodeGen::storeDefault(const Storage& storage)
{
    auto value = defaultValue(*storage.type);
    if( !value )
        return std::unexpected(std::move(value.error()));
    _builder.CreateStore(value->value, storage.slot);
    return {};
}

bool IRCodeGen::currentBlockTerminated() const
{
    auto* block = _builder.GetInsertBlock();
    return block != nullptr && !block->empty() && block->back().isTerminator();
}

// Ստեղծում է նոր block ընթացիկ ենթածրագրի ֆունկցիայում։
llvm::BasicBlock* IRCodeGen::createBlock(std::string_view name)
{
    return llvm::BasicBlock::Create(_context, llvm::StringRef{name.data(), name.size()}, _frame->function);
}

// Scalar արտահայտությունը ստուգվում է ըստ սպասվող տիպի։
std::expected<llvm::Value*, Error> IRCodeGen::emitScalar(Expression& node, ScalarType::Name expected, std::string_view message)
{
    auto value = emit(node);
    if( !value )
        return std::unexpected(std::move(value.error()));
    if( !value->isScalar() || value->type->base()._name != expected )
        return std::unexpected(Error{node.line, std::string{message}});
    return value->value;
}

// Պայմանի արտահայտությունը պետք է լինի scalar BOOL։
std::expected<llvm::Value*, Error> IRCodeGen::emitCondition(Expression& node)
{
    return emitScalar(node, ScalarType::Name::Bool, "IR code generation requires a BOOL condition");
}

// Սահմանային արտահայտությունը պետք է լինի scalar REAL։
std::expected<llvm::Value*, Error> IRCodeGen::emitReal(Expression& node)
{
    return emitScalar(node, ScalarType::Name::Real, "IR code generation requires a REAL expression");
}

// Բաց block-ը branch է անում նշված block-ին։
void IRCodeGen::branchIfOpen(llvm::BasicBlock* target)
{
    if( !currentBlockTerminated() )
        _builder.CreateBr(target);
}

// Անհասանելի block-ը ավարտվում է unreachable-ով՝ հետագա հրամանները բաց թողնելու համար։
void IRCodeGen::markUnreachableIfDead(llvm::BasicBlock* block)
{
    if( block->hasNPredecessorsOrMore(1) || (!block->empty() && block->back().isTerminator()) )
        return;
    const auto point = _builder.saveIP();
    _builder.SetInsertPoint(block);
    _builder.CreateUnreachable();
    _builder.restoreIP(point);
}

llvm::FunctionType* IRCodeGen::createFunctionType(const SubroutineSignature& ss) const
{
    const auto returnsText = ss.returnType != nullptr && ss.returnType->_name == ScalarType::Name::Text;

    std::vector<llvm::Type*> parameters;
    parameters.reserve(ss.parameters.size() + returnsText);

    if( returnsText )
        parameters.push_back(fromCerasusType(*ss.returnType));

    for( const auto* parameter : ss.parameters ) {
        switch( parameter->kind ) {
            case NodeKind::ScalarType:
                parameters.push_back(fromCerasusType(
                    static_cast<const ScalarType&>(*parameter)));
                break;
            case NodeKind::ArrayType:
                parameters.push_back(fromCerasusType(
                    static_cast<const ArrayType&>(*parameter)));
                break;
            default:
                std::unreachable();
        }
    }

    auto* returnType = llvm::Type::getVoidTy(_context);
    if( ss.returnType != nullptr && !returnsText )
        returnType = fromCerasusType(*ss.returnType);

    return llvm::FunctionType::get(returnType, parameters, false);
}

llvm::Type* IRCodeGen::fromCerasusType(const ScalarType& t) const
{
    switch( t._name ) {
        case ScalarType::Name::Bool:
            return llvm::Type::getInt1Ty(_context);
        case ScalarType::Name::Real:
            return llvm::Type::getDoubleTy(_context);
        case ScalarType::Name::Text:
            return llvm::PointerType::getUnqual(_context);
    }

    std::unreachable();
}

llvm::Type* IRCodeGen::fromCerasusType(const ArrayType&) const
{
    return llvm::PointerType::getUnqual(_context);
}

} // namespace avium
