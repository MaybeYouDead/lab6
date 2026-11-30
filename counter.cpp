#include <atomic>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <thread>

constexpr int iterations = 11 * 100000;

#if defined(COUNTER_Atomic)
std::atomic<int> counter{0};
#else
int counter = 0;
#endif

#if defined(COUNTER_Mutex)
std::mutex counterMutex;
#endif

void increment()
{
    for (int i = 0; i < iterations; ++i) {
#if defined(COUNTER_Mutex)
        std::lock_guard lock(counterMutex);
#endif
        ++counter;
    }
}

int main()
{
    const auto start = std::chrono::steady_clock::now();
    std::thread first(increment);
    std::thread second(increment);
    first.join();
    second.join();
    const auto elapsed = std::chrono::steady_clock::now() - start;

    std::cout << "Очікуване значення: " << 2 * iterations << '\n'
              << "Фактичне значення: " << counter << '\n'
              << "Час, мс: " << std::fixed << std::setprecision(3)
              << std::chrono::duration<double, std::milli>(elapsed).count() << '\n';
}
