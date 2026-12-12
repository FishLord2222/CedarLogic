#ifndef CEDAR_LOGIC_PARALLEL_H
#define CEDAR_LOGIC_PARALLEL_H
#include <condition_variable>
#include <exception>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

// Synchronous, owner-thread executor for independent net calculations only.
// Workers are created on demand, sleep without polling, and join on destruction.
// Circuit mutations and event processing never execute on these workers.
class LogicParallel {
public:
    LogicParallel() = default;
    ~LogicParallel();
    LogicParallel(const LogicParallel &) = delete;
    LogicParallel &operator=(const LogicParallel &) = delete;
    unsigned run(size_t count, unsigned threads, const std::function<void(size_t)> &work);
private:
    void execute(unsigned index);
    std::vector<std::thread> workers;
    std::mutex mutex;
    std::condition_variable ready, finished;
    bool stopping = false;
    size_t generation = 0, count = 0;
    unsigned participants = 1, pending = 0;
    std::function<void(size_t)> job;
    std::exception_ptr failure;
};
#endif
