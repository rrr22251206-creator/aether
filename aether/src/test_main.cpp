#include "Diagnostics.h"

#include <iostream>

int main()
{
    aether::TestReport report = aether::runAll();
    std::cout << report.text << std::endl;
    return report.ok() ? 0 : 1;
}
