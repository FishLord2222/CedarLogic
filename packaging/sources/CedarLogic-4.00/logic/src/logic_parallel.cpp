#include "logic_parallel.h"
#include <algorithm>
#include <system_error>

#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
LogicParallel::~LogicParallel() = default;
unsigned LogicParallel::run(size_t size, unsigned,
                           const std::function<void(size_t)> &work) {
    for (size_t i=0; i<size; ++i) work(i);
    return 1;
}
#else
LogicParallel::~LogicParallel() {
    { std::lock_guard<std::mutex> lock(mutex); stopping = true; }
    ready.notify_all();
    for (auto &worker : workers) worker.join();
}

void LogicParallel::execute(unsigned index) {
    try {
        for (size_t i=index; i<count; i+=participants) job(i);
    } catch (...) {
        std::lock_guard<std::mutex> lock(mutex);
        if (!failure) failure = std::current_exception();
    }
}

unsigned LogicParallel::run(size_t size, unsigned requested,
                           const std::function<void(size_t)> &work) {
    requested = static_cast<unsigned>(std::min<size_t>(size, std::max(1u, std::min(4u, requested))));
    if (requested <= 1) {
        for (size_t i=0; i<size; ++i) work(i);
        return 1;
    }
    std::unique_lock<std::mutex> lock(mutex);
    while (workers.size()+1 < requested) {
        unsigned index = static_cast<unsigned>(workers.size()+1);
        size_t seen = generation;
        try {
            // Reserve before launching: a failed vector allocation must not
            // destroy a newly launched, joinable temporary std::thread.
            workers.reserve(3);
            workers.emplace_back([this,index,seen]() mutable {
                std::unique_lock<std::mutex> workerLock(mutex);
                for (;;) {
                    ready.wait(workerLock,[&] { return stopping || generation != seen; });
                    if (stopping) return;
                    seen = generation;
                    if (index >= participants) continue;
                    workerLock.unlock();
                    execute(index);
                    workerLock.lock();
                    if (--pending == 0) finished.notify_one();
                }
            });
        } catch (const std::system_error &) {
            // A constrained host can still compute the same result serially.
            break;
        }
    }
    participants = std::min(requested, static_cast<unsigned>(workers.size()+1));
    count = size;
    job = work;
    failure = nullptr;
    pending = participants-1;
    ++generation;
    lock.unlock();
    ready.notify_all();
    execute(0);
    lock.lock();
    finished.wait(lock,[&] { return pending == 0; });
    job = {};
    auto error = failure;
    lock.unlock();
    if (error) std::rethrow_exception(error);
    return participants;
}
#endif
