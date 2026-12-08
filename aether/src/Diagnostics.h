#pragma once

#include <string>

namespace aether {

struct TestReport {
    int passed = 0;
    int failed = 0;
    std::string text;
    bool ok() const { return failed == 0; }
};

TestReport runAll();

}
