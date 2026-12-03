#include <catch2/catch_test_macros.hpp>

#include "diagnostics.hxx"

#include <sstream>
#include <string>

using namespace avium;

TEST_CASE("Diagnostics records the first error in an advance window", "[diagnostics]")
{
    Diagnostics diagnostics;

    diagnostics.mark(3, "first");
    diagnostics.mark(3, "ignored");

    CHECK(diagnostics.count() == 1);
    REQUIRE(diagnostics.errors().size() == 1);
    CHECK(std::get<0>(diagnostics.errors().front()) == 3);
    CHECK(std::get<1>(diagnostics.errors().front()) == "first");
}

TEST_CASE("Diagnostics accepts a new error after advance", "[diagnostics]")
{
    Diagnostics diagnostics;

    diagnostics.mark(1, "first");
    diagnostics.advance();
    diagnostics.mark(2, "second");

    CHECK(diagnostics.count() == 2);
    REQUIRE(diagnostics.errors().size() == 2);
    CHECK(std::get<0>(diagnostics.errors()[1]) == 2);
    CHECK(std::get<1>(diagnostics.errors()[1]) == "second");
}

TEST_CASE("Diagnostics caps stored errors but keeps the total count", "[diagnostics]")
{
    Diagnostics diagnostics;

    for( unsigned int line = 1; line <= Diagnostics::MaxErrors + 2; ++line ) {
        diagnostics.advance();
        diagnostics.mark(line, "message");
    }

    CHECK(diagnostics.count() == Diagnostics::MaxErrors + 2);
    CHECK(diagnostics.errors().size() == Diagnostics::MaxErrors);
    CHECK(std::get<0>(diagnostics.errors().back()) == Diagnostics::MaxErrors);
}

TEST_CASE("Diagnostics preserves registration order", "[diagnostics]")
{
    Diagnostics diagnostics;

    diagnostics.mark(3, "third");
    diagnostics.advance();
    diagnostics.mark(1, "first");
    diagnostics.advance();
    diagnostics.mark(2, "second");

    REQUIRE(diagnostics.errors().size() == 3);
    CHECK(std::get<0>(diagnostics.errors()[0]) == 3);
    CHECK(std::get<0>(diagnostics.errors()[1]) == 1);
    CHECK(std::get<0>(diagnostics.errors()[2]) == 2);
}

TEST_CASE("Diagnostics formats an error as line and message", "[diagnostics]")
{
    const Error error{12, "bad input"};
    std::ostringstream output;

    output << error;

    CHECK(output.str() == "12: bad input");
}
