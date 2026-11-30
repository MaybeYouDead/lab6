#include <barrier>
#include <iostream>
#include <mutex>
#include <syncstream>
#include <thread>

std::mutex mutexA;
std::mutex mutexB;
std::barrier syncPoint(2);

void task(int id)
{
#if !defined(LOCK_Ordered)
    auto& first = id == 1 ? mutexA : mutexB;
    auto& second = id == 1 ? mutexB : mutexA;
#endif
#if defined(LOCK_Deadlock)
    std::lock_guard firstLock(first);
    std::osyncstream(std::cout) << "Потік " << id << " захопив "
                               << (id == 1 ? "mutexA" : "mutexB") << std::endl;
    syncPoint.arrive_and_wait();
    std::osyncstream(std::cout) << "Потік " << id << " очікує "
                               << (id == 1 ? "mutexB" : "mutexA") << std::endl;
    std::lock_guard secondLock(second);
#elif defined(LOCK_Scoped)
    syncPoint.arrive_and_wait();
    std::scoped_lock lock(first, second);
#else
    syncPoint.arrive_and_wait();
    std::lock_guard lockA(mutexA);
    std::lock_guard lockB(mutexB);
#endif
    std::osyncstream(std::cout) << "Потік " << id << " захопив обидва м'ютекси\n";
}

int main()
{
    std::thread first(task, 1);
    std::thread second(task, 2);
    first.join();
    second.join();
    std::cout << "Програму завершено.\n";
}
