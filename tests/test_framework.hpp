#pragma once

#include <exception>
#include <iostream>
#include <string>

namespace testfw {

inline int failedChecks = 0;
inline int passedChecks = 0;

inline void fail(const std::string& message) {
    ++failedChecks;
    std::cerr << "ERROR: " << message << '\n';
}

inline void pass() {
    ++passedChecks;
}

inline void expectTrue(bool condition, const std::string& message) {
    if (condition) {
        pass();
    } else {
        fail(message);
    }
}

inline void expectFalse(bool condition, const std::string& message) {
    expectTrue(!condition, message);
}

template <typename Expected, typename Actual>
void expectEqual(const Expected& expected, const Actual& actual,
                 const std::string& message) {
    if (expected == actual) {
        pass();
        return;
    }

    fail(message);
}

template <typename Function>
void expectNoThrow(Function function, const std::string& message) {
    try {
        function();
        pass();
    } catch (const std::exception& error) {
        fail(message + " threw an exception: " + error.what());
    }
}

template <typename Exception, typename Function>
void expectThrows(Function function, const std::string& message) {
    try {
        function();
        fail(message + " did not throw an exception");
    } catch (const Exception&) {
        pass();
    } catch (const std::exception& error) {
        fail(message + " threw a different exception: " + error.what());
    }
}

inline int finish() {
    if (failedChecks != 0) {
        std::cerr << "Failed checks: " << failedChecks
                  << ", passed: " << passedChecks << '\n';
        return 1;
    }

    std::cout << "All checks passed: " << passedChecks << '\n';
    return 0;
}

}  // namespace testfw
