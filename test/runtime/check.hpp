#ifndef APPLICATION_TEST_CHECK_HPP
#define APPLICATION_TEST_CHECK_HPP

#include <iostream>

inline int failures = 0;

#define CHECK(condition)                                                       \
    do {                                                                       \
        if (!(condition)) {                                                    \
            std::cerr << __FILE__ << ":" << __LINE__ << " " #condition "\n";  \
            ++failures;                                                        \
        }                                                                      \
    } while (0)

#endif
