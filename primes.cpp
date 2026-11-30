#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <future>
#include <iomanip>
#include <iostream>
#include <vector>

bool isPrime(int number)
{
    if (number < 2) return false;
    if (number % 2 == 0) return number == 2;

    for (int divisor = 3; divisor <= number / divisor; divisor += 2) {
        if (number % divisor == 0) return false;
    }
    return true;
}

std::int64_t sumPrimes(int begin, int end)
{
    std::int64_t sum = 0;
    for (int number = begin; number < end; ++number) {
        if (isPrime(number)) sum += number;
    }
    return sum;
}

std::int64_t sumPrimesParallel(int begin, int end, int taskCount)
{
    std::vector<std::future<std::int64_t>> tasks;
    for (int i = 0; i < taskCount; ++i) {
        const int left = begin + (end - begin) * i / taskCount;
        const int right = begin + (end - begin) * (i + 1) / taskCount;
        tasks.push_back(std::async(std::launch::async, sumPrimes, left, right));
    }

    std::int64_t sum = 0;
    for (auto& task : tasks) {
        sum += task.get();
    }
    return sum;
}

int main()
{
    using Clock = std::chrono::steady_clock;
    constexpr int repeats = 5;
    std::cout << "Межа | Задач | Послідовно, мс | Паралельно, мс | S | E | Сума\n";
    std::cout << std::fixed << std::setprecision(4);
    for (int upper : {1000, 100000, 3000000}) {
        for (int taskCount : {2, 4, 8}) {
            std::array<double, repeats> sequentialTimes{}, parallelTimes{};
            std::int64_t sequential = 0;
            for (int i = 0; i < repeats; ++i) {
                const auto first = Clock::now();
                sequential = sumPrimes(2, upper + 1);
                const auto second = Clock::now();
                const auto parallel = sumPrimesParallel(2, upper + 1, taskCount);
                const auto third = Clock::now();
                if (parallel != sequential) {
                    std::cerr << "Суми не збігаються.\n";
                    return 1;
                }
                sequentialTimes[i] = std::chrono::duration<double, std::milli>(second - first).count();
                parallelTimes[i] = std::chrono::duration<double, std::milli>(third - second).count();
            }
            std::sort(sequentialTimes.begin(), sequentialTimes.end());
            std::sort(parallelTimes.begin(), parallelTimes.end());
            const double sequentialMs = sequentialTimes[repeats / 2];
            const double parallelMs = parallelTimes[repeats / 2];
            const double speedup = sequentialMs / parallelMs;
            std::cout << upper << " | " << taskCount << " | " << sequentialMs << " | "
                      << parallelMs << " | " << speedup << " | " << speedup / taskCount
                      << " | " << sequential << '\n';
        }
    }
}
