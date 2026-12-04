#include <catch2/catch_test_macros.hpp>

#include "test_codegen.hxx"

#include <llvm/ExecutionEngine/ExecutionEngine.h>
#include <llvm/ExecutionEngine/MCJIT.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/TargetSelect.h>

#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

using namespace avium;
using namespace avium::test;

namespace {

// MCJIT-ի համար պետք է initialize անել նաև native AsmPrinter-ը։
class Jit {
public:
    explicit Jit(Compiled compiled)
        : _compiled{std::move(compiled)}
    {
        REQUIRE_FALSE(llvm::InitializeNativeTarget());
        REQUIRE_FALSE(llvm::InitializeNativeTargetAsmPrinter());

        for( auto& function : *_compiled.module )
            _functions.emplace(function.getName().str(), &function);

        std::string error;
        llvm::EngineBuilder builder{std::move(_compiled.module)};
        builder.setEngineKind(llvm::EngineKind::JIT);
        builder.setErrorStr(&error);
        _engine.reset(builder.create());
        INFO(error);
        REQUIRE(_engine != nullptr);
        _engine->finalizeObject();
    }

    double call(std::string_view name, std::vector<double> arguments = {}) const
    {
        return callReal(name, std::move(arguments));
    }

    double callReal(std::string_view name, std::vector<double> arguments = {}) const
    {
        void* address = addressOf(name);

        switch( arguments.size() ) {
            case 0:
                return reinterpret_cast<double (*)()>(address)();
            case 1:
                return reinterpret_cast<double (*)(double)>(address)(arguments[0]);
            case 2:
                return reinterpret_cast<double (*)(double, double)>(address)(arguments[0], arguments[1]);
            case 3:
                return reinterpret_cast<double (*)(double, double, double)>(address)(arguments[0], arguments[1], arguments[2]);
            case 4:
                return reinterpret_cast<double (*)(double, double, double, double)>(address)(arguments[0], arguments[1], arguments[2], arguments[3]);
            case 5:
                return reinterpret_cast<double (*)(double, double, double, double, double)>(address)(arguments[0], arguments[1], arguments[2], arguments[3], arguments[4]);
            default:
                REQUIRE(false);
                return 0.0;
        }
    }

    bool callBool(std::string_view name, std::vector<bool> arguments = {}) const
    {
        void* address = addressOf(name);

        switch( arguments.size() ) {
            case 0:
                return reinterpret_cast<bool (*)()>(address)();
            case 1:
                return reinterpret_cast<bool (*)(bool)>(address)(arguments[0]);
            case 2:
                return reinterpret_cast<bool (*)(bool, bool)>(address)(arguments[0], arguments[1]);
            default:
                REQUIRE(false);
                return false;
        }
    }

private:
    void* addressOf(std::string_view name) const
    {
        const auto symbol = _compiled.symbols.lookupSubroutine(name);
        REQUIRE(symbol.has_value());
        const auto found = _functions.find("avium.subroutine." + std::to_string(*symbol));
        REQUIRE(found != _functions.end());

        void* address = _engine->getPointerToFunction(found->second);
        REQUIRE(address != nullptr);
        return address;
    }

    Compiled _compiled;
    std::unique_ptr<llvm::ExecutionEngine> _engine;
    std::unordered_map<std::string, llvm::Function*> _functions;
};

Compiled compileFunctions(std::string_view functions)
{
    return compileSource(std::string{functions} + "\nSUB Main\nEND SUB\n");
}

} // namespace

TEST_CASE("executes IF/ELSEIF/ELSE branches", "[codegen-execution]")
{
    Jit jit{compileFunctions(
        "SUB Choose(x AS REAL) AS REAL\n"
        "IF x < 0 THEN\n"
        "RETURN 1\n"
        "ELSEIF x = 0 THEN\n"
        "RETURN 2\n"
        "ELSE\n"
        "RETURN 3\n"
        "END IF\n"
        "END SUB\n")};

    CHECK(jit.call("Choose", {-1.0}) == 1.0);
    CHECK(jit.call("Choose", {0.0}) == 2.0);
    CHECK(jit.call("Choose", {1.0}) == 3.0);
}

TEST_CASE("executes IF followed by unreachable code", "[codegen-execution]")
{
    Jit jit{compileFunctions(
        "SUB DeadCode() AS REAL\n"
        "DIM x AS REAL\n"
        "IF TRUE THEN\n"
        "RETURN 7\n"
        "ELSE\n"
        "RETURN 8\n"
        "END IF\n"
        "LET x = 9\n"
        "RETURN x\n"
        "END SUB\n")};

    CHECK(jit.call("DeadCode") == 7.0);
}

TEST_CASE("executes WHILE loops", "[codegen-execution]")
{
    Jit jit{compileFunctions(
        "SUB SumTo(n AS REAL) AS REAL\n"
        "DIM i AS REAL\n"
        "DIM total AS REAL\n"
        "LET i = 1\n"
        "WHILE i <= n\n"
        "LET total = total + i\n"
        "LET i = i + 1\n"
        "END WHILE\n"
        "RETURN total\n"
        "END SUB\n")};

    CHECK(jit.call("SumTo", {5.0}) == 15.0);
    CHECK(jit.call("SumTo", {0.0}) == 0.0);
}

TEST_CASE("executes FOR loops with all step directions", "[codegen-execution]")
{
    Jit jit{compileFunctions(
        "SUB LastUp() AS REAL\n"
        "FOR i = 1 TO 5\n"
        "END FOR\n"
        "RETURN i\n"
        "END SUB\n"
        "SUB LastDown() AS REAL\n"
        "FOR i = 5 TO 1 STEP -1\n"
        "END FOR\n"
        "RETURN i\n"
        "END SUB\n"
        "SUB ZeroIterations() AS REAL\n"
        "FOR i = 5 TO 1\n"
        "END FOR\n"
        "RETURN i\n"
        "END SUB\n"
        "SUB MutatingCounter() AS REAL\n"
        "FOR i = 1 TO 5\n"
        "LET i = 10\n"
        "END FOR\n"
        "RETURN i\n"
        "END SUB\n")};

    CHECK(jit.call("LastUp") == 6.0);
    CHECK(jit.call("LastDown") == 0.0);
    CHECK(jit.call("ZeroIterations") == 5.0);
    CHECK(jit.call("MutatingCounter") == 11.0);
}

TEST_CASE("executes FOR with bounds evaluated once", "[codegen-execution]")
{
    Jit jit{compileFunctions(
        "SUB EndOnce() AS REAL\n"
        "DIM limit AS REAL\n"
        "DIM count AS REAL\n"
        "LET limit = 3\n"
        "FOR i = 1 TO limit\n"
        "LET limit = 1\n"
        "LET count = count + 1\n"
        "END FOR\n"
        "RETURN count\n"
        "END SUB\n")};

    CHECK(jit.call("EndOnce") == 3.0);
}

TEST_CASE("executes early RETURN from loops", "[codegen-execution]")
{
    Jit jit{compileFunctions(
        "SUB FindFor() AS REAL\n"
        "FOR i = 1 TO 10\n"
        "IF i = 3 THEN\n"
        "RETURN i\n"
        "END IF\n"
        "END FOR\n"
        "RETURN 0\n"
        "END SUB\n"
        "SUB FindWhile() AS REAL\n"
        "DIM i AS REAL\n"
        "WHILE i < 10\n"
        "LET i = i + 1\n"
        "IF i = 4 THEN\n"
        "RETURN i\n"
        "END IF\n"
        "END WHILE\n"
        "RETURN 0\n"
        "END SUB\n")};

    CHECK(jit.call("FindFor") == 3.0);
    CHECK(jit.call("FindWhile") == 4.0);
}

TEST_CASE("executes scalar function calls", "[codegen-execution]")
{
    Jit jit{compileFunctions(
        "SUB Add(a AS REAL, b AS REAL) AS REAL\n"
        "RETURN a + b\n"
        "END SUB\n"
        "SUB Mul(a AS REAL, b AS REAL) AS REAL\n"
        "RETURN a * b\n"
        "END SUB\n"
        "SUB Sum3(a AS REAL, b AS REAL, c AS REAL) AS REAL\n"
        "RETURN a + b + c\n"
        "END SUB\n"
        "SUB IsPositive(x AS REAL) AS BOOL\n"
        "IF x > 0 THEN\n"
        "RETURN TRUE\n"
        "END IF\n"
        "RETURN FALSE\n"
        "END SUB\n"
        "SUB Choose(x AS REAL) AS REAL\n"
        "IF IsPositive(x) THEN\n"
        "RETURN 1\n"
        "END IF\n"
        "RETURN 0\n"
        "END SUB\n"
        "SUB Nested() AS REAL\n"
        "RETURN Add(Mul(2, 3), 4)\n"
        "END SUB\n")};

    CHECK(jit.call("Add", {2.0, 3.0}) == 5.0);
    CHECK(jit.call("Mul", {2.0, 3.0}) == 6.0);
    CHECK(jit.call("Sum3", {1.0, 2.0, 3.0}) == 6.0);
    CHECK(jit.call("Choose", {5.0}) == 1.0);
    CHECK(jit.call("Choose", {-1.0}) == 0.0);
    CHECK(jit.call("Nested") == 10.0);
}

TEST_CASE("executes many arguments and copies scalars by value", "[codegen-execution]")
{
    Jit jit{compileFunctions(
        "SUB Sum5(a AS REAL, b AS REAL, c AS REAL, d AS REAL, e AS REAL) AS REAL\n"
        "RETURN a + b + c + d + e\n"
        "END SUB\n"
        "SUB Zero() AS REAL\n"
        "RETURN 0\n"
        "END SUB\n"
        "SUB Bump(x AS REAL) AS REAL\n"
        "LET x = x + 1\n"
        "RETURN x\n"
        "END SUB\n"
        "SUB Caller() AS REAL\n"
        "DIM x AS REAL\n"
        "LET x = 5\n"
        "RETURN x * 100 + Bump(x)\n"
        "END SUB\n")};

    CHECK(jit.call("Sum5", {1.0, 2.0, 3.0, 4.0, 5.0}) == 15.0);
    CHECK(jit.call("Zero") == 0.0);
    CHECK(jit.call("Caller") == 506.0);
}

TEST_CASE("executes forward, recursive and mutual calls", "[codegen-execution]")
{
    Jit jit{compileFunctions(
        "SUB Fact(n AS REAL) AS REAL\n"
        "IF n <= 1 THEN\n"
        "RETURN 1\n"
        "END IF\n"
        "RETURN n * Fact(n - 1)\n"
        "END SUB\n"
        "SUB Fib(n AS REAL) AS REAL\n"
        "IF n <= 1 THEN\n"
        "RETURN n\n"
        "END IF\n"
        "RETURN Fib(n - 1) + Fib(n - 2)\n"
        "END SUB\n"
        "SUB Power(base AS REAL, exponent AS REAL) AS REAL\n"
        "IF exponent = 0 THEN\n"
        "RETURN 1\n"
        "END IF\n"
        "RETURN base * Power(base, exponent - 1)\n"
        "END SUB\n"
        "SUB IsEven(n AS REAL) AS BOOL\n"
        "IF n = 0 THEN\n"
        "RETURN TRUE\n"
        "END IF\n"
        "RETURN IsOdd(n - 1)\n"
        "END SUB\n"
        "SUB IsOdd(n AS REAL) AS BOOL\n"
        "IF n = 0 THEN\n"
        "RETURN FALSE\n"
        "END IF\n"
        "RETURN IsEven(n - 1)\n"
        "END SUB\n"
        "SUB EvenToReal(n AS REAL) AS REAL\n"
        "IF IsEven(n) THEN\n"
        "RETURN 1\n"
        "END IF\n"
        "RETURN 0\n"
        "END SUB\n"
        "SUB OddToReal(n AS REAL) AS REAL\n"
        "IF IsOdd(n) THEN\n"
        "RETURN 1\n"
        "END IF\n"
        "RETURN 0\n"
        "END SUB\n"
        "SUB Gcd(x AS REAL, y AS REAL) AS REAL\n"
        "WHILE x * y <> 0\n"
        "IF x > y THEN\n"
        "LET x = x - y\n"
        "ELSE\n"
        "LET y = y - x\n"
        "END IF\n"
        "END WHILE\n"
        "RETURN x + y\n"
        "END SUB\n"
        "SUB Forward() AS REAL\n"
        "RETURN Later(21)\n"
        "END SUB\n"
        "SUB Later(x AS REAL) AS REAL\n"
        "RETURN x * 2\n"
        "END SUB\n"
        "SUB Interconnected() AS REAL\n"
        "RETURN Fact(5) + Later(1)\n"
        "END SUB\n")};

    CHECK(jit.call("Fact", {5.0}) == 120.0);
    CHECK(jit.call("Fact", {0.0}) == 1.0);
    CHECK(jit.call("Fib", {10.0}) == 55.0);
    CHECK(jit.call("Power", {2.0, 10.0}) == 1024.0);
    CHECK(jit.call("EvenToReal", {10.0}) == 1.0);
    CHECK(jit.call("EvenToReal", {7.0}) == 0.0);
    CHECK(jit.call("OddToReal", {7.0}) == 1.0);
    CHECK(jit.call("OddToReal", {10.0}) == 0.0);
    CHECK(jit.call("Gcd", {18.0, 192.0}) == 6.0);
    CHECK(jit.call("Forward") == 42.0);
    CHECK(jit.call("Interconnected") == 122.0);
}

TEST_CASE("executes procedure calls", "[codegen-execution]")
{
    Jit jit{compileFunctions(
        "SUB Touch(x AS REAL)\n"
        "DIM y AS REAL\n"
        "LET y = x + 1\n"
        "END SUB\n"
        "SUB Run() AS REAL\n"
        "CALL Touch 5\n"
        "RETURN 7\n"
        "END SUB\n")};

    CHECK(jit.call("Run") == 7.0);
}

TEST_CASE("executes nested loops and repeated DIM", "[codegen-execution]")
{
    Jit jit{compileFunctions(
        "SUB NestedFor() AS REAL\n"
        "DIM total AS REAL\n"
        "FOR i = 1 TO 3\n"
        "FOR j = 1 TO 2\n"
        "LET total = total + 1\n"
        "END FOR\n"
        "END FOR\n"
        "RETURN total\n"
        "END SUB\n"
        "SUB NestedWhile() AS REAL\n"
        "DIM i AS REAL\n"
        "DIM total AS REAL\n"
        "WHILE i < 3\n"
        "DIM j AS REAL\n"
        "WHILE j < 2\n"
        "LET j = j + 1\n"
        "LET total = total + 1\n"
        "END WHILE\n"
        "LET i = i + 1\n"
        "END WHILE\n"
        "RETURN total\n"
        "END SUB\n")};

    CHECK(jit.call("NestedFor") == 6.0);
    CHECK(jit.call("NestedWhile") == 6.0);
}
