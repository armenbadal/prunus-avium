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
