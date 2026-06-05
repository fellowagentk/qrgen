#include <exception>
#include <iostream>

#include "test_framework.hpp"

void runQrModuleTests();
void runBmpModuleTests();
void runCliModuleTests();

int main() {
    try {
        runQrModuleTests();
        runBmpModuleTests();
        runCliModuleTests();
    } catch (const std::exception& error) {
        testfw::fail(std::string("Unexpected exception: ") + error.what());
    }

    return testfw::finish();
}
