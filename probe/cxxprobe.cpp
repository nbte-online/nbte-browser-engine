// cxxprobe.cpp - does the static libc++ runtime work on QNX 6.5? threads, mutex/condvar, exceptions, thread_local,
// static init, std::string/map/function/shared_ptr, chrono. Prints PASS/FAIL lines.
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

static int fails;
#define CHECK(c) do { bool ok_ = (c); std::printf("%s %s\n", ok_ ? "PASS" : "FAIL", #c); if (!ok_) fails++; } while (0)

struct Global { std::string s = "static-init"; Global() { s += "-ok"; } };
static Global g;
thread_local int tls_counter = 5;

int main()
{
    CHECK(g.s == "static-init-ok");
    bool caught = false;
    try { throw std::runtime_error("boom"); } catch (const std::exception &e) { caught = std::string(e.what()) == "boom"; }
    CHECK(caught);
    int nested = 0;
    try { try { throw 42; } catch (int v) { nested = v; throw; } } catch (int v) { nested += v; }
    CHECK(nested == 84);

    std::map<std::string, int> m{{"a", 1}, {"b", 2}};
    std::function<int(int)> f = [&](int x) { return x + m["b"]; };
    CHECK(f(40) == 42);
    auto sp = std::make_shared<std::vector<int>>(1000, 7);
    CHECK(sp->size() == 1000 && (*sp)[999] == 7);

    std::mutex mu; std::condition_variable cv; int ready = 0; std::atomic<int> sum{0};
    std::vector<std::thread> ts;
    for (int i = 0; i < 4; i++)
        ts.emplace_back([&, i] {
            tls_counter += i;                      // each thread has its own copy (starts at 5)
            sum += tls_counter;
            std::lock_guard<std::mutex> l(mu); ready++; cv.notify_all();
        });
    { std::unique_lock<std::mutex> l(mu); cv.wait(l, [&] { return ready == 4; }); }
    for (auto &t : ts) t.join();
    CHECK(sum == 5 * 4 + 0 + 1 + 2 + 3);
    CHECK(tls_counter == 5);

    std::recursive_mutex rm; rm.lock(); CHECK(rm.try_lock()); rm.unlock(); rm.unlock();
    auto t0 = std::chrono::steady_clock::now();
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
    CHECK(ms >= 25 && ms < 500);
    std::timed_mutex tm; tm.lock();
    std::thread([&] { CHECK(!tm.try_lock_for(std::chrono::milliseconds(20))); }).join();
    tm.unlock();
    std::printf("hardware_concurrency=%u\n", std::thread::hardware_concurrency());
    std::printf("%s (%d failed)\n", fails ? "SOME FAILED" : "ALL PASS", fails);
    return fails;
}
