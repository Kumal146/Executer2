#ifndef THREADING_H
#define THREADING_H

#include <functional>
#include <vector>
#include <atomic>
#include <cstdint>

// --- fwEvent (FiveM event system replica) ---
namespace fx
{
    template<typename... Args>
    class fwEvent
    {
    public:
        using TFunc = std::function<bool(Args...)>;

        struct callback
        {
            TFunc function;
            callback* next = nullptr;
            size_t cookie = (size_t)-1;

            callback(TFunc func) : function(func) {}
            ~callback() { while (next) { auto n = next->next; delete next; next = n; } }
        };

        callback* m_callbacks = nullptr;
        size_t m_connectCookie = 0;

        ~fwEvent() { Reset(); }

        size_t Connect(TFunc func)
        {
            auto cookie = m_connectCookie++;
            auto cb = new callback(func);
            cb->cookie = cookie;

            if (!m_callbacks)
            {
                m_callbacks = cb;
            }
            else
            {
                auto cur = m_callbacks;
                while (cur->next) cur = cur->next;
                cur->next = cb;
            }
            return cookie;
        }

        void Disconnect(size_t cookie)
        {
            if (cookie == (size_t)-1) return;
            callback* prev = nullptr;
            for (auto cb = m_callbacks; cb; cb = cb->next)
            {
                if (cb->cookie == cookie)
                {
                    if (prev) prev->next = cb->next;
                    else m_callbacks = cb->next;
                    cb->next = nullptr;
                    delete cb;
                    break;
                }
                prev = cb;
            }
        }

        void Reset()
        {
            while (m_callbacks)
            {
                auto n = m_callbacks->next;
                m_callbacks->next = nullptr;
                delete m_callbacks;
                m_callbacks = n;
            }
        }

        bool operator()(Args... args) const
        {
            for (auto cb = m_callbacks; cb; cb = cb->next)
                if (!cb->function(args...)) return false;
            return true;
        }
    };
}

// --- Spinlock (avoids msvcp140.dll mutex crashes) ---
class SpinLock
{
    std::atomic_flag m_flag = ATOMIC_FLAG_INIT;
public:
    void lock() { while (m_flag.test_and_set(std::memory_order_acquire)) { _mm_pause(); } }
    void unlock() { m_flag.clear(std::memory_order_release); }
};

// --- Forward declarations ---
namespace threading
{
    bool init();
    void shutdown();
    void queue_task(std::function<void()> task);
    void set_tick_callback(std::function<void()> callback);
    bool is_ready();
}

#endif
