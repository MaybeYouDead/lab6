#include <algorithm>
#include <array>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <iomanip>
#include <iostream>
#include <latch>
#include <mutex>
#include <queue>
#include <stdexcept>
#include <string>
#include <string_view>
#include <syncstream>
#include <thread>
#include <vector>

using namespace std::chrono_literals;

struct Request {
    int id;
    int sizeMb;
};

constexpr std::array sizes{2, 5, 3, 4, 1, 5, 3, 2, 4, 5, 1, 3};
std::queue<Request> requests;
std::mutex queueMutex;
std::condition_variable condition;
std::condition_variable downloadTurn;
bool finished = false;
std::size_t peak = 0;
int nextId = 1;
std::vector<int> completed;

void producer(std::latch& ready, bool notify)
{
    ready.wait();
    for (std::size_t i = 0; i < sizes.size(); ++i) {
        Request request{static_cast<int>(i + 1), sizes[i]};
        {
            std::lock_guard lock(queueMutex);
            requests.push(request);
            peak = std::max(peak, requests.size());
            std::osyncstream(std::cout)
                << "Додано файл " << request.id << " (" << request.sizeMb << " МБ)\n";
        }
        if (notify) {
            condition.notify_one();
        }
        std::this_thread::sleep_for(70ms);
    }

    {
        std::lock_guard lock(queueMutex);
        finished = true;
        std::osyncstream(std::cout) << "Виробник завершив додавання.\n";
    }
    condition.notify_all();
}

void consumer(int id, int delayMs, std::latch& ready)
{
    std::unique_lock lock(queueMutex);
    ready.count_down();
    while (true) {
        condition.wait(lock, [] { return !requests.empty() || finished; });
        if (requests.empty() && finished) {
            break;
        }

        Request request = requests.front();
        requests.pop();
        downloadTurn.wait(lock, [&] { return request.id == nextId; });
        lock.unlock();

        for (int mb = 1; mb <= request.sizeMb; ++mb) {
            std::this_thread::sleep_for(std::chrono::milliseconds(delayMs));
            std::osyncstream(std::cout)
                << "Споживач " << id << ", файл " << request.id << ": "
                << mb << '/' << request.sizeMb << " МБ ("
                << 100 * mb / request.sizeMb << " %)\n";
        }

        lock.lock();
        completed.push_back(request.id);
        ++nextId;
        downloadTurn.notify_all();
    }
}

int main(int argc, char* argv[])
{
    int consumerCount = 2;
    int delayMs = 25;
    const bool notify = argc < 4;
    try {
        if (argc > 1) consumerCount = std::stoi(argv[1]);
        if (argc > 2) delayMs = std::stoi(argv[2]);
        if (argc > 4 || (consumerCount != 1 && consumerCount != 2 && consumerCount != 4) ||
            delayMs < 1 || delayMs > 1000 || (argc == 4 && argv[3] != std::string_view("--no-notify"))) {
            throw std::invalid_argument("parameters");
        }
    } catch (const std::exception&) {
        std::cerr << "Запуск: Downloads [1|2|4] [мс на МБ] [--no-notify]\n";
        return 1;
    }

    std::latch ready(consumerCount);
    std::vector<std::thread> consumers;
    const auto start = std::chrono::steady_clock::now();
    for (int id = 1; id <= consumerCount; ++id) {
        consumers.emplace_back(consumer, id, delayMs, std::ref(ready));
    }
    std::thread source(producer, std::ref(ready), notify);
    source.join();
    for (auto& worker : consumers) {
        worker.join();
    }
    const auto elapsed = std::chrono::steady_clock::now() - start;

    bool inOrder = completed.size() == sizes.size();
    for (std::size_t i = 0; i < completed.size(); ++i) {
        inOrder = inOrder && completed[i] == static_cast<int>(i + 1);
    }
    std::cout << "Створено: " << sizes.size() << ", завершено: " << completed.size()
              << ", порядок FIFO: " << (inOrder ? "так" : "ні") << '\n'
              << "Максимум у черзі: " << peak << '\n'
              << "Час, мс: " << std::fixed << std::setprecision(3)
              << std::chrono::duration<double, std::milli>(elapsed).count() << '\n';
    return inOrder ? 0 : 2;
}
