#include <catch2/catch_test_macros.hpp>

#include "test_ast.hxx"
#include "test_codegen.hxx"

#include <string>
#include <string_view>
#include <tuple>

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

TEST_CASE("subroutine declaration reports a missing binding", "[codegen-calls]")
{
    auto compiled = compileSource(
        "SUB Helper\n"
        "END SUB\n"
        "SUB Main\n"
        "END SUB\n");

    auto* helper = findSubroutine(*compiled.program, "Helper");
    REQUIRE(helper != nullptr);
    compiled.model.bind(helper->id(), UnknownSymbol);

    auto result = IRCodeGen{*compiled.context, *compiled.program, compiled.symbols, compiled.model}.generate();
    REQUIRE_FALSE(result);
    CHECK(std::get<0>(result.error()) == helper->line);
    CHECK(std::get<1>(result.error()).find("valid subroutine symbol") != std::string::npos);
}

TEST_CASE("subroutine declaration rejects an invalid symbol id", "[codegen-calls]")
{
    auto compiled = compileSource(
        "SUB Helper\n"
        "END SUB\n"
        "SUB Main\n"
        "END SUB\n");

    auto* helper = findSubroutine(*compiled.program, "Helper");
    REQUIRE(helper != nullptr);
    compiled.model.bind(helper->id(), static_cast<SymbolId>(compiled.symbols.size() + 1));

    auto result = IRCodeGen{*compiled.context, *compiled.program, compiled.symbols, compiled.model}.generate();
    REQUIRE_FALSE(result);
    CHECK(std::get<0>(result.error()) == helper->line);
    CHECK(std::get<1>(result.error()).find("valid subroutine symbol") != std::string::npos);
}

TEST_CASE("parameter declaration reports a missing binding", "[codegen-calls]")
{
    auto compiled = compileSource(
        "SUB Echo(x AS REAL) AS REAL\n"
        "RETURN x\n"
        "END SUB\n"
        "SUB Main\n"
        "END SUB\n");

    auto* echo = findSubroutine(*compiled.program, "Echo");
    REQUIRE(echo != nullptr);
    REQUIRE(echo->_parameters.size() == 1);
    compiled.model.bind(echo->_parameters.front()->id(), UnknownSymbol);

    auto result = IRCodeGen{*compiled.context, *compiled.program, compiled.symbols, compiled.model}.generate();
    REQUIRE_FALSE(result);
    CHECK(std::get<0>(result.error()) == echo->_parameters.front()->line);
    CHECK(std::get<1>(result.error()).find("valid variable symbol") != std::string::npos);
}
