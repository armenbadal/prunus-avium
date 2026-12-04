#include <catch2/catch_test_macros.hpp>

#include "test_codegen.hxx"

#include <llvm/IR/BasicBlock.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Module.h>

#include <cstddef>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

using namespace avium;
using namespace avium::test;

namespace {

std::vector<const llvm::BasicBlock*> successors(const llvm::BasicBlock& block)
{
    std::vector<const llvm::BasicBlock*> result;
    const auto* terminator = block.getTerminator();
    REQUIRE(terminator != nullptr);
    for( unsigned int i = 0; i < terminator->getNumSuccessors(); ++i )
        result.push_back(terminator->getSuccessor(i));
    return result;
}

const llvm::BasicBlock* soleSuccessor(const llvm::BasicBlock& block)
{
    const auto targets = successors(block);
    REQUIRE(targets.size() == 1);
    return targets.front();
}

const llvm::BasicBlock* bodyBlock(const llvm::Function& function)
{
    REQUIRE(function.size() >= 2);
    return &*std::next(function.begin());
}

const llvm::BasicBlock* cleanupBlock(const llvm::Function& function)
{
    REQUIRE(function.size() >= 3);
    return &*std::next(std::next(function.begin()));
}

const llvm::Function* subroutine(const Compiled& compiled, std::string_view name)
{
    const auto symbol = compiled.symbols.lookupSubroutine(name);
    REQUIRE(symbol.has_value());
    const auto* function = compiled.module->getFunction("avium.subroutine." + std::to_string(*symbol));
    REQUIRE(function != nullptr);
    return function;
}

std::size_t returnCount(const llvm::Function& function)
{
    std::size_t count = 0;
    for( const auto& block : function )
        if( llvm::isa<llvm::ReturnInst>(block.getTerminator()) )
            ++count;
    return count;
}

const llvm::FCmpInst* comparisonIn(const llvm::BasicBlock& block)
{
    for( const auto& instruction : block )
        if( const auto* comparison = llvm::dyn_cast<llvm::FCmpInst>(&instruction) )
            return comparison;
    return nullptr;
}

const llvm::BinaryOperator* floatAddIn(const llvm::BasicBlock& block)
{
    for( const auto& instruction : block )
        if( const auto* operation = llvm::dyn_cast<llvm::BinaryOperator>(&instruction);
            operation != nullptr && operation->getOpcode() == llvm::Instruction::FAdd )
            return operation;
    return nullptr;
}

const llvm::BasicBlock* loopIncrement(const llvm::BasicBlock* condition)
{
    const auto* function = condition->getParent();
    REQUIRE(function != nullptr);
    for( const auto& block : *function ) {
        const auto* terminator = block.getTerminator();
        if( terminator == nullptr || terminator->getNumSuccessors() != 1 )
            continue;
        if( terminator->getSuccessor(0) == condition && floatAddIn(block) != nullptr )
            return &block;
    }
    return nullptr;
}

struct ForShape {
    const llvm::BasicBlock* condition{};
    const llvm::BasicBlock* body{};
    const llvm::BasicBlock* increment{};
    const llvm::BasicBlock* exit{};
    const llvm::FCmpInst* comparison{};
    const llvm::BinaryOperator* addition{};
};

ForShape forShapeFrom(const llvm::BasicBlock* condition)
{
    ForShape shape;
    shape.condition = condition;
    REQUIRE(llvm::isa<llvm::CondBrInst>(shape.condition->getTerminator()));

    const auto targets = successors(*shape.condition);
    REQUIRE(targets.size() == 2);
    shape.body = targets[0];
    shape.exit = targets[1];
    shape.increment = loopIncrement(shape.condition);
    REQUIRE(shape.increment != nullptr);
    shape.comparison = comparisonIn(*shape.condition);
    shape.addition = floatAddIn(*shape.increment);
    return shape;
}

ForShape forShape(const llvm::Function& function)
{
    return forShapeFrom(soleSuccessor(*bodyBlock(function)));
}

} // namespace

TEST_CASE("IR code generator lowers a simple IF", "[ircodegen][codegen-controlflow]")
{
    auto compiled = compileSource(
        "SUB Main\n"
        "DIM flag AS BOOL\n"
        "IF flag THEN\n"
        "LET flag = FALSE\n"
        "END IF\n"
        "END SUB\n");
    const auto* function = mainFunction(compiled);
    REQUIRE(function != nullptr);
    const auto& body = *std::next(function->begin());
    const auto* condition = soleSuccessor(body);
    REQUIRE(llvm::isa<llvm::CondBrInst>(condition->getTerminator()));

    const auto targets = successors(*condition);
    REQUIRE(targets.size() == 2);
    const auto* thenBlock = targets[0];
    const auto* merge = targets[1];
    CHECK(soleSuccessor(*thenBlock) == merge);
    CHECK(soleSuccessor(*merge) == &*std::next(std::next(function->begin())));
}

TEST_CASE("IR code generator lowers IF with ELSEIF and ELSE", "[ircodegen][codegen-controlflow]")
{
    auto compiled = compileSource(
        "SUB Main\n"
        "DIM flag AS BOOL\n"
        "IF flag THEN\n"
        "LET flag = FALSE\n"
        "ELSEIF NOT flag THEN\n"
        "LET flag = TRUE\n"
        "ELSE\n"
        "LET flag = FALSE\n"
        "END IF\n"
        "END SUB\n");
    const auto* function = mainFunction(compiled);
    REQUIRE(function != nullptr);
    CHECK(function->size() == 9);

    const auto* firstCondition = soleSuccessor(*std::next(function->begin()));
    const auto firstTargets = successors(*firstCondition);
    REQUIRE(firstTargets.size() == 2);
    const auto* firstThen = firstTargets[0];
    const auto* secondCondition = firstTargets[1];
    REQUIRE(llvm::isa<llvm::CondBrInst>(secondCondition->getTerminator()));

    const auto secondTargets = successors(*secondCondition);
    REQUIRE(secondTargets.size() == 2);
    const auto* secondThen = secondTargets[0];
    const auto* alternative = secondTargets[1];
    CHECK(soleSuccessor(*firstThen) == soleSuccessor(*secondThen));
    CHECK(soleSuccessor(*firstThen) == soleSuccessor(*alternative));
}

TEST_CASE("IR code generator keeps nested IF blocks separate", "[ircodegen][codegen-controlflow]")
{
    auto compiled = compileSource(
        "SUB Main\n"
        "DIM flag AS BOOL\n"
        "IF flag THEN\n"
        "IF flag THEN\n"
        "LET flag = FALSE\n"
        "END IF\n"
        "END IF\n"
        "END SUB\n");
    const auto* function = mainFunction(compiled);
    REQUIRE(function != nullptr);

    const auto* outerCondition = soleSuccessor(*std::next(function->begin()));
    const auto outerTargets = successors(*outerCondition);
    REQUIRE(outerTargets.size() == 2);
    const auto* outerThen = outerTargets[0];
    const auto* outerMerge = outerTargets[1];

    const auto* innerCondition = soleSuccessor(*outerThen);
    const auto innerTargets = successors(*innerCondition);
    REQUIRE(innerTargets.size() == 2);
    const auto* innerThen = innerTargets[0];
    const auto* innerMerge = innerTargets[1];

    CHECK(soleSuccessor(*innerThen) == innerMerge);
    CHECK(soleSuccessor(*innerMerge) == outerMerge);
    CHECK(soleSuccessor(*outerMerge) == &*std::next(std::next(function->begin())));
}

TEST_CASE("IR code generator lowers a short-circuit IF condition", "[ircodegen][codegen-controlflow]")
{
    auto compiled = compileSource(
        "SUB Main\n"
        "DIM flag AS BOOL\n"
        "IF flag AND TRUE THEN\n"
        "LET flag = FALSE\n"
        "END IF\n"
        "END SUB\n");
    const auto* function = mainFunction(compiled);
    REQUIRE(function != nullptr);

    const auto* conditionEntry = soleSuccessor(*std::next(function->begin()));
    REQUIRE(llvm::isa<llvm::CondBrInst>(conditionEntry->getTerminator()));
    const auto entryTargets = successors(*conditionEntry);
    REQUIRE(entryTargets.size() == 2);
    const auto* rightHandSide = entryTargets[0];
    const auto* conditionEnd = entryTargets[1];
    CHECK(soleSuccessor(*rightHandSide) == conditionEnd);
    REQUIRE(llvm::isa<llvm::CondBrInst>(conditionEnd->getTerminator()));

    const auto branchTargets = successors(*conditionEnd);
    REQUIRE(branchTargets.size() == 2);
    CHECK(soleSuccessor(*branchTargets[0]) == branchTargets[1]);
}

TEST_CASE("IR code generator handles empty IF branches", "[ircodegen][codegen-controlflow]")
{
    auto compiled = compileSource(
        "SUB Main\n"
        "DIM flag AS BOOL\n"
        "IF flag THEN\n"
        "ELSE\n"
        "END IF\n"
        "END SUB\n");
    const auto* function = mainFunction(compiled);
    REQUIRE(function != nullptr);

    const auto* condition = soleSuccessor(*std::next(function->begin()));
    const auto targets = successors(*condition);
    REQUIRE(targets.size() == 2);
    const auto* thenBlock = targets[0];
    const auto* alternative = targets[1];
    const auto* merge = soleSuccessor(*thenBlock);
    CHECK(merge == soleSuccessor(*alternative));
    CHECK(soleSuccessor(*merge) == &*std::next(std::next(function->begin())));
}

TEST_CASE("IR code generator branches RETURN through cleanup", "[ircodegen][codegen-controlflow]")
{
    auto compiled = compileSource(
        "SUB Pick(flag AS BOOL) AS REAL\n"
        "IF flag THEN\n"
        "RETURN 1\n"
        "END IF\n"
        "RETURN 2\n"
        "END SUB\n"
        "SUB Main\n"
        "END SUB\n");
    const auto* function = subroutine(compiled, "Pick");
    const auto* cleanup = &*std::next(std::next(function->begin()));
    CHECK(returnCount(*function) == 1);
    CHECK(llvm::isa<llvm::ReturnInst>(cleanup->getTerminator()));

    const auto* condition = soleSuccessor(*std::next(function->begin()));
    const auto targets = successors(*condition);
    REQUIRE(targets.size() == 2);
    CHECK(soleSuccessor(*targets[0]) == cleanup);
    CHECK(soleSuccessor(*targets[1]) == cleanup);
}

TEST_CASE("IR code generator skips code after an all-return IF", "[ircodegen][codegen-controlflow]")
{
    auto compiled = compileSource(
        "SUB Pick(flag AS BOOL) AS REAL\n"
        "DIM x AS REAL\n"
        "IF flag THEN\n"
        "RETURN 1\n"
        "ELSE\n"
        "RETURN 2\n"
        "END IF\n"
        "LET x = 3\n"
        "RETURN x\n"
        "END SUB\n"
        "SUB Main\n"
        "END SUB\n");
    const auto* function = subroutine(compiled, "Pick");
    const auto* cleanup = &*std::next(std::next(function->begin()));
    CHECK(returnCount(*function) == 1);
    CHECK(llvm::isa<llvm::ReturnInst>(cleanup->getTerminator()));

    const auto* condition = soleSuccessor(*std::next(function->begin()));
    const auto targets = successors(*condition);
    REQUIRE(targets.size() == 2);
    CHECK(soleSuccessor(*targets[0]) == cleanup);
    CHECK(soleSuccessor(*targets[1]) == cleanup);

    const llvm::BasicBlock* merge = nullptr;
    for( const auto& block : *function )
        if( llvm::isa<llvm::UnreachableInst>(block.getTerminator()) )
            merge = &block;
    REQUIRE(merge != nullptr);
    CHECK(merge->size() == 1);
}

TEST_CASE("IR code generator lowers a simple WHILE", "[ircodegen][codegen-controlflow]")
{
    auto compiled = compileSource(
        "SUB Main\n"
        "DIM flag AS BOOL\n"
        "WHILE flag\n"
        "LET flag = FALSE\n"
        "END WHILE\n"
        "LET flag = TRUE\n"
        "END SUB\n");
    const auto* function = mainFunction(compiled);
    REQUIRE(function != nullptr);

    const auto* condition = soleSuccessor(*bodyBlock(*function));
    REQUIRE(llvm::isa<llvm::CondBrInst>(condition->getTerminator()));
    const auto targets = successors(*condition);
    REQUIRE(targets.size() == 2);
    const auto* loopBody = targets[0];
    const auto* exit = targets[1];

    CHECK(soleSuccessor(*loopBody) == condition);
    CHECK(soleSuccessor(*exit) == cleanupBlock(*function));
    CHECK(!loadsIn(*condition).empty());
    CHECK(!storesIn(*exit).empty());
}

TEST_CASE("IR code generator keeps nested WHILE blocks separate", "[ircodegen][codegen-controlflow]")
{
    auto compiled = compileSource(
        "SUB Main\n"
        "DIM outer AS BOOL\n"
        "DIM inner AS BOOL\n"
        "WHILE outer\n"
        "WHILE inner\n"
        "LET inner = FALSE\n"
        "END WHILE\n"
        "LET outer = FALSE\n"
        "END WHILE\n"
        "END SUB\n");
    const auto* function = mainFunction(compiled);
    REQUIRE(function != nullptr);

    const auto* outerCondition = soleSuccessor(*bodyBlock(*function));
    const auto outerTargets = successors(*outerCondition);
    REQUIRE(outerTargets.size() == 2);
    const auto* outerBody = outerTargets[0];
    const auto* outerExit = outerTargets[1];

    const auto* innerCondition = soleSuccessor(*outerBody);
    const auto innerTargets = successors(*innerCondition);
    REQUIRE(innerTargets.size() == 2);
    const auto* innerBody = innerTargets[0];
    const auto* innerExit = innerTargets[1];

    CHECK(soleSuccessor(*innerBody) == innerCondition);
    CHECK(soleSuccessor(*innerExit) == outerCondition);
    CHECK(soleSuccessor(*outerExit) == cleanupBlock(*function));
}

TEST_CASE("IR code generator branches WHILE RETURN through cleanup", "[ircodegen][codegen-controlflow]")
{
    auto compiled = compileSource(
        "SUB Find(flag AS BOOL) AS REAL\n"
        "WHILE flag\n"
        "RETURN 1\n"
        "END WHILE\n"
        "RETURN 2\n"
        "END SUB\n"
        "SUB Main\n"
        "END SUB\n");
    const auto* function = subroutine(compiled, "Find");
    const auto* condition = soleSuccessor(*bodyBlock(*function));
    const auto targets = successors(*condition);
    REQUIRE(targets.size() == 2);
    const auto* loopBody = targets[0];
    const auto* exit = targets[1];

    CHECK(returnCount(*function) == 1);
    CHECK(soleSuccessor(*loopBody) == cleanupBlock(*function));
    CHECK(soleSuccessor(*exit) == cleanupBlock(*function));
}

TEST_CASE("IR code generator handles an empty WHILE body", "[ircodegen][codegen-controlflow]")
{
    auto compiled = compileSource(
        "SUB Main\n"
        "DIM flag AS BOOL\n"
        "WHILE flag\n"
        "END WHILE\n"
        "END SUB\n");
    const auto* function = mainFunction(compiled);
    REQUIRE(function != nullptr);

    const auto* condition = soleSuccessor(*bodyBlock(*function));
    const auto targets = successors(*condition);
    REQUIRE(targets.size() == 2);
    CHECK(soleSuccessor(*targets[0]) == condition);
    CHECK(soleSuccessor(*targets[1]) == cleanupBlock(*function));
}

TEST_CASE("IR code generator recalculates a short-circuit WHILE condition", "[ircodegen][codegen-controlflow]")
{
    auto compiled = compileSource(
        "SUB Main\n"
        "DIM flag AS BOOL\n"
        "WHILE flag AND TRUE\n"
        "LET flag = FALSE\n"
        "END WHILE\n"
        "END SUB\n");
    const auto* function = mainFunction(compiled);
    REQUIRE(function != nullptr);

    const auto* conditionEntry = soleSuccessor(*bodyBlock(*function));
    const auto entryTargets = successors(*conditionEntry);
    REQUIRE(entryTargets.size() == 2);
    const auto* rightHandSide = entryTargets[0];
    const auto* conditionEnd = entryTargets[1];
    CHECK(soleSuccessor(*rightHandSide) == conditionEnd);
    REQUIRE(llvm::isa<llvm::CondBrInst>(conditionEnd->getTerminator()));

    const auto branchTargets = successors(*conditionEnd);
    REQUIRE(branchTargets.size() == 2);
    CHECK(soleSuccessor(*branchTargets[0]) == conditionEntry);
    CHECK(soleSuccessor(*branchTargets[1]) == cleanupBlock(*function));
}

TEST_CASE("IR code generator lowers FOR step directions", "[ircodegen][codegen-controlflow]")
{
    SECTION("default step")
    {
        auto compiled = compileSource(
            "SUB Main\n"
            "FOR i = 1 TO 3\n"
            "END FOR\n"
            "END SUB\n");
        const auto shape = forShape(*mainFunction(compiled));
        REQUIRE(shape.comparison != nullptr);
        CHECK(shape.comparison->getPredicate() == llvm::CmpInst::FCMP_OLE);
        REQUIRE(shape.addition != nullptr);
        const auto* step = llvm::dyn_cast<llvm::ConstantFP>(shape.addition->getOperand(1));
        REQUIRE(step != nullptr);
        CHECK(step->getValueAPF().convertToDouble() == 1.0);
    }

    SECTION("positive step")
    {
        auto compiled = compileSource(
            "SUB Main\n"
            "FOR i = 1 TO 5 STEP +2\n"
            "END FOR\n"
            "END SUB\n");
        const auto shape = forShape(*mainFunction(compiled));
        REQUIRE(shape.comparison != nullptr);
        CHECK(shape.comparison->getPredicate() == llvm::CmpInst::FCMP_OLE);
        REQUIRE(shape.addition != nullptr);
        const auto* step = llvm::dyn_cast<llvm::ConstantFP>(shape.addition->getOperand(1));
        REQUIRE(step != nullptr);
        CHECK(step->getValueAPF().convertToDouble() == 2.0);
    }

    SECTION("negative step")
    {
        auto compiled = compileSource(
            "SUB Main\n"
            "FOR i = 5 TO 1 STEP -2\n"
            "END FOR\n"
            "END SUB\n");
        const auto shape = forShape(*mainFunction(compiled));
        REQUIRE(shape.comparison != nullptr);
        CHECK(shape.comparison->getPredicate() == llvm::CmpInst::FCMP_OGE);
        REQUIRE(shape.addition != nullptr);
        const auto* step = llvm::dyn_cast<llvm::ConstantFP>(shape.addition->getOperand(1));
        REQUIRE(step != nullptr);
        CHECK(step->getValueAPF().convertToDouble() == -2.0);
    }
}

TEST_CASE("IR code generator evaluates FOR bounds once", "[ircodegen][codegen-controlflow]")
{
    auto compiled = compileSource(
        "SUB Main\n"
        "DIM start AS REAL\n"
        "DIM limit AS REAL\n"
        "DIM count AS REAL\n"
        "LET start = 1\n"
        "LET limit = 3\n"
        "FOR i = start TO limit\n"
        "LET limit = 1\n"
        "LET count = count + 1\n"
        "END FOR\n"
        "END SUB\n");
    const auto* function = mainFunction(compiled);
    REQUIRE(function != nullptr);

    const auto shape = forShape(*function);
    const auto preheaderLoads = loadsIn(*bodyBlock(*function));
    const auto conditionLoads = loadsIn(*shape.condition);
    const auto incrementLoads = loadsIn(*shape.increment);
    REQUIRE(preheaderLoads.size() == 2);
    REQUIRE(conditionLoads.size() == 1);
    REQUIRE(incrementLoads.size() == 1);
    CHECK(conditionLoads.front()->getPointerOperand() == incrementLoads.front()->getPointerOperand());
    for( const auto* load : preheaderLoads )
        CHECK(load->getPointerOperand() != conditionLoads.front()->getPointerOperand());
}

TEST_CASE("IR code generator uses the current FOR counter value", "[ircodegen][codegen-controlflow]")
{
    auto compiled = compileSource(
        "SUB Main\n"
        "FOR i = 1 TO 5\n"
        "LET i = 10\n"
        "END FOR\n"
        "END SUB\n");
    const auto shape = forShape(*mainFunction(compiled));
    const auto conditionLoads = loadsIn(*shape.condition);
    const auto incrementLoads = loadsIn(*shape.increment);
    const auto bodyStores = storesIn(*shape.body);
    REQUIRE(conditionLoads.size() == 1);
    REQUIRE(incrementLoads.size() == 1);
    REQUIRE(bodyStores.size() == 1);
    CHECK(conditionLoads.front()->getPointerOperand() == incrementLoads.front()->getPointerOperand());
    CHECK(conditionLoads.front()->getPointerOperand() == bodyStores.front()->getPointerOperand());
}

TEST_CASE("IR code generator keeps the FOR counter after zero iterations", "[ircodegen][codegen-controlflow]")
{
    auto compiled = compileSource(
        "SUB Main\n"
        "DIM x AS REAL\n"
        "FOR i = 5 TO 1\n"
        "END FOR\n"
        "LET x = i\n"
        "END SUB\n");
    const auto shape = forShape(*mainFunction(compiled));
    const auto conditionLoads = loadsIn(*shape.condition);
    const auto exitLoads = loadsIn(*shape.exit);
    const auto exitStores = storesIn(*shape.exit);
    REQUIRE(conditionLoads.size() == 1);
    REQUIRE(exitLoads.size() == 1);
    REQUIRE(exitStores.size() == 1);
    CHECK(exitLoads.front()->getPointerOperand() == conditionLoads.front()->getPointerOperand());
}

TEST_CASE("IR code generator keeps nested FOR blocks separate", "[ircodegen][codegen-controlflow]")
{
    auto compiled = compileSource(
        "SUB Main\n"
        "FOR i = 1 TO 3\n"
        "FOR j = 1 TO 2\n"
        "END FOR\n"
        "END FOR\n"
        "END SUB\n");
    const auto* function = mainFunction(compiled);
    REQUIRE(function != nullptr);

    const auto outer = forShape(*function);
    const auto inner = forShapeFrom(soleSuccessor(*outer.body));

    CHECK(soleSuccessor(*inner.increment) == inner.condition);
    CHECK(soleSuccessor(*inner.exit) == outer.increment);
    CHECK(soleSuccessor(*outer.increment) == outer.condition);
    CHECK(soleSuccessor(*outer.exit) == cleanupBlock(*function));
}

TEST_CASE("IR code generator branches FOR RETURN through cleanup", "[ircodegen][codegen-controlflow]")
{
    auto compiled = compileSource(
        "SUB Find() AS REAL\n"
        "FOR i = 1 TO 10\n"
        "RETURN i\n"
        "END FOR\n"
        "RETURN 0\n"
        "END SUB\n"
        "SUB Main\n"
        "END SUB\n");
    const auto* function = subroutine(compiled, "Find");
    CHECK(function->size() == 6);
    CHECK(returnCount(*function) == 1);

    const auto* condition = soleSuccessor(*bodyBlock(*function));
    const auto targets = successors(*condition);
    REQUIRE(targets.size() == 2);
    const auto* loopBody = targets[0];
    const auto* exit = targets[1];
    CHECK(soleSuccessor(*loopBody) == cleanupBlock(*function));
    CHECK(soleSuccessor(*exit) == cleanupBlock(*function));
}

TEST_CASE("IR code generator routes every nested RETURN through one cleanup", "[ircodegen][codegen-controlflow]")
{
    auto compiled = compileSource(
        "SUB Pick(flag AS BOOL) AS REAL\n"
        "DIM x AS REAL\n"
        "IF flag THEN\n"
        "RETURN 1\n"
        "END IF\n"
        "WHILE flag\n"
        "IF flag THEN\n"
        "RETURN 2\n"
        "END IF\n"
        "END WHILE\n"
        "FOR i = 1 TO 3\n"
        "IF flag THEN\n"
        "RETURN 3\n"
        "END IF\n"
        "END FOR\n"
        "RETURN x\n"
        "END SUB\n"
        "SUB Main\n"
        "END SUB\n");
    const auto* function = subroutine(compiled, "Pick");
    const auto* cleanup = cleanupBlock(*function);
    CHECK(returnCount(*function) == 1);

    const auto* result = llvm::dyn_cast<llvm::ReturnInst>(cleanup->getTerminator());
    REQUIRE(result != nullptr);
    const auto* loaded = llvm::dyn_cast<llvm::LoadInst>(result->getReturnValue());
    REQUIRE(loaded != nullptr);
    const auto* slot = llvm::dyn_cast<llvm::AllocaInst>(loaded->getPointerOperand());
    REQUIRE(slot != nullptr);
    CHECK(slot->getParent() == &function->getEntryBlock());

    std::size_t returns = 0;
    for( const auto& block : *function ) {
        if( &block == &function->getEntryBlock() || &block == cleanup )
            continue;
        for( const auto& instruction : block ) {
            const auto* store = llvm::dyn_cast<llvm::StoreInst>(&instruction);
            if( store == nullptr || store->getPointerOperand() != slot )
                continue;
            ++returns;
            CHECK(store->getNextNode() == block.getTerminator());
            const auto* branch = llvm::dyn_cast<llvm::UncondBrInst>(block.getTerminator());
            REQUIRE(branch != nullptr);
            CHECK(branch->getSuccessor(0) == cleanup);
        }
    }
    CHECK(returns == 4);
}
