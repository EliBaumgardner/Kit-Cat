#pragma once

import std;

#if defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>
#endif

/*
    System is the operating system's own interface the tests call directly rather than through
    JUCE: on macOS, CoreFoundation, whose run loop TestProcessor turns while a test waits for work
    the processor hands to the message thread. The build compiles this header once as a header
    unit, and a file takes it with `import "Support/System.h";`.
*/
