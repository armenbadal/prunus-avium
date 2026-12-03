#include <catch2/catch_test_macros.hpp>

#include "astlisp.hxx"
#include "test_ast.hxx"

#include <sstream>

using namespace avium;
using test::NodeList;

namespace {

Program::Ptr program(NodeList<Subroutine> subroutines)
{
    return node<Program>(std::move(subroutines), 1);
}

Subroutine::Ptr subroutine(std::string_view name, Sequence::Ptr body)
{
    return node<Subroutine>(
        name, NodeList<Parameter>{}, nullptr, std::move(body), 1);
}

std::string emit(Program::Ptr value)
{
    std::ostringstream output;
    AstLisp{}.emit(*value, output);
    return output.str();
}

} // namespace

TEST_CASE("AstLisp emits an empty program", "[astlisp]")
{
    CHECK(emit(program({})) == "(avium-program :subroutines)\n");
}

TEST_CASE("AstLisp emits scalar and array types", "[astlisp]")
{
    AstLisp lisper;
    Type::Ptr scalar = node<ScalarType>(ScalarType::Name::Text, 1);
    CHECK(lisper.format(*scalar) == "(avium-scalar-type :name \"TEXT\")");

    Type::Ptr array = node<ArrayType>(
        node<ScalarType>(ScalarType::Name::Real, 1), node<Number>(3.0, 1), 1);
    CHECK(lisper.format(*array) == "(avium-array-type :base (avium-scalar-type :name \"REAL\") :size (avium-number :value 3))");
}

TEST_CASE("AstLisp emits expressions and statements", "[astlisp]")
{
    auto value = node<Binary>(Operation::Add, node<Number>(1.0, 1), node<Number>(2.0, 1), 1);
    auto assignment = node<Let>(node<Variable>("result", 1), nullptr, std::move(value), 1);
    auto body = node<Sequence>(NodeList<Statement>{std::move(assignment)}, 1);

    const auto result = emit(program({subroutine("Main", std::move(body))}));
    CHECK(result.find("(avium-binary :operation \"+\"") != std::string::npos);
    CHECK(result.find("(avium-let") != std::string::npos);
    CHECK(result.find("(avium-sequence :items") != std::string::npos);
}

TEST_CASE("AstLisp emits calls and indexed assignments", "[astlisp]")
{
    auto call = node<Call>("Print", NodeList<Expression>{node<Text>("hello", 1)}, 1);
    auto assignment = node<Let>(node<Variable>("items", 1), node<Number>(0.0, 1),
        node<Text>("value", 1), 1);
    auto body = node<Sequence>(
        NodeList<Statement>{std::move(call), std::move(assignment)}, 1);

    const auto result = emit(program({subroutine("Main", std::move(body))}));
    CHECK(result.find("(avium-call :callee \"Print\"") != std::string::npos);
    CHECK(result.find(":index (avium-number :value 0)") != std::string::npos);
}

TEST_CASE("AstLisp emits return statements", "[astlisp]")
{
    auto returnStatement = node<Return>(node<Boolean>(true, 1), 1);
    auto body = node<Sequence>(
        NodeList<Statement>{std::move(returnStatement)}, 1);

    const auto result = emit(program({subroutine("Main", std::move(body))}));
    CHECK(result.find("(avium-return :value (avium-boolean :value T))") != std::string::npos);
}

TEST_CASE("AstLisp covers the remaining AST node kinds", "[astlisp]")
{
    auto dim = node<Dim>("x", node<ScalarType>(ScalarType::Name::Real, 1), 1);
    auto apply = node<Apply>("F", NodeList<Expression>{node<Number>(1.0, 1)}, 1);
    auto unary = node<Unary>(Operation::Sub, std::move(apply), 1);
    auto let = node<Let>(node<Variable>("x", 1), nullptr, std::move(unary), 1);
    auto ifBranch = node<IfBranch>(node<Boolean>(true, 1),
        node<Sequence>(NodeList<Statement>{std::move(let)}, 1), 1);
    auto conditional = node<If>(NodeList<IfBranch>{std::move(ifBranch)}, nullptr, 1);
    auto whileLoop = node<While>(node<Boolean>(false, 1),
        node<Sequence>(NodeList<Statement>{}, 1), 1);
    auto forLoop = node<For>(node<Variable>("i", 1), node<Number>(1.0, 1),
        node<Number>(2.0, 1), node<Number>(1.0, 1),
        node<Sequence>(NodeList<Statement>{}, 1), 1);
    auto call = node<Call>("Print", NodeList<Expression>{node<Text>("x", 1)}, 1);
    auto returnStatement = node<Return>(node<Number>(0.0, 1), 1);
    auto body = node<Sequence>(NodeList<Statement>{std::move(dim),
                                   std::move(conditional), std::move(whileLoop),
                                   std::move(forLoop), std::move(call),
                                   std::move(returnStatement)},
        1);
    auto function = node<Subroutine>("F", NodeList<Parameter>{},
        node<ScalarType>(ScalarType::Name::Real, 1), std::move(body), 1);
    const auto ast = program({std::move(function)});

    const auto result = AstLisp{}.format(*ast);
    CHECK(result.find("(avium-dim") != std::string::npos);
    CHECK(result.find("(avium-if") != std::string::npos);
    CHECK(result.find("(avium-if-branch") != std::string::npos);
    CHECK(result.find("(avium-while") != std::string::npos);
    CHECK(result.find("(avium-for") != std::string::npos);
    CHECK(result.find("(avium-apply") != std::string::npos);
    CHECK(result.find("(avium-unary") != std::string::npos);
    CHECK(result.find("(avium-variable") != std::string::npos);
    CHECK(result.find("(avium-subroutine") != std::string::npos);
}

TEST_CASE("AstLisp formats booleans, numbers and repeats deterministically", "[astlisp]")
{
    AstLisp lisper;
    auto boolean = node<Boolean>(false, 1);
    auto number = node<Number>(1.5, 1);
    auto program = node<Program>(NodeList<Subroutine>{}, 1);

    CHECK(lisper.format(*boolean) == "(avium-boolean :value NIL)");
    CHECK(lisper.format(*number) == "(avium-number :value 1.5)");
    CHECK(lisper.format(*program) == lisper.format(*program));
}

TEST_CASE("AstLisp emit appends exactly one newline", "[astlisp]")
{
    const auto result = emit(program({}));

    REQUIRE(result.ends_with('\n'));
    CHECK(result.rfind('\n') == result.size() - 1);
}
