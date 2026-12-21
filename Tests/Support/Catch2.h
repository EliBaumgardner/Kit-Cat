#pragma once

import std;

#include <catch2/catch_session.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

/*
    Catch2 is the test framework every Kit-Cat test program is written in: the TEST_CASE, SECTION,
    REQUIRE and CHECK macros, the generators the matching and analyser tests run over, the
    floating-point matchers the analyser tests compare levels and pitches with, and the session
    JuceTestMain runs. The build compiles this header once as a header unit, and a test file takes
    it with `import "Support/Catch2.h";`, which carries the macros an import of a named module
    could not.
*/
