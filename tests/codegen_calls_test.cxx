#include <catch2/catch_test_macros.hpp>

#include "test_ast.hxx"
#include "test_codegen.hxx"

#include <string_view>

using namespace avium;
using namespace avium::test;

TEST_CASE("call harness finds predeclared subroutines", "[codegen-calls]")
{
    auto compiled = compileSource(
        "SUB Helper\n"
        "END SUB\n"
        "SUB Main\n"
        "END SUB\n");

    const auto* helper = subroutineFunction(compiled, "Helper");
    CHECK(helper->hasInternalLinkage());
    CHECK(helper->getReturnType()->isVoidTy());
    CHECK(callInstructionsIn(*helper).empty());
    CHECK(callInstructionsIn(*mainFunction(compiled)).empty());
}

TEST_CASE("call harness locates AST call and apply nodes", "[codegen-calls]")
{
    auto apply = node<Apply>("Helper", NodeList<Expression>{}, 9);
    auto returned = node<Return>(std::move(apply), 9);
    auto call = node<Call>("Helper", NodeList<Expression>{}, 7);
    auto main = node<Subroutine>("Main", NodeList<Parameter>{}, nullptr,
        node<Sequence>(NodeList<Statement>{std::move(call), std::move(returned)}, 1), 1);
    auto program = node<Program>(NodeList<Subroutine>{std::move(main)}, 1);

    const auto* foundCall = findCall(*program);
    REQUIRE(foundCall != nullptr);
    CHECK(foundCall->line == 7);

    const auto* foundApply = findApply(*program);
    REQUIRE(foundApply != nullptr);
    CHECK(foundApply->line == 9);
}
