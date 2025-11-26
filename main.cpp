#include <iostream>
#include <coroutine>

struct Task {
    struct promise_type {
        std::coroutine_handle<> next_handle = nullptr;

        std::coroutine_handle<> opponent_handle = nullptr;

        std::suspend_always initial_suspend() { return {}; }
        std::suspend_always final_suspend() noexcept { return {}; }

        void return_void() {}
        void unhandled_exception() { std::terminate(); }

        Task get_return_object() {
            return Task{ std::coroutine_handle<promise_type>::from_promise(*this) };
        }
    };

    std::coroutine_handle<promise_type> handle;

    Task(std::coroutine_handle<promise_type> h) : handle(h) {}
    Task(Task&& other) noexcept : handle(other.handle) { other.handle = nullptr; }
    Task& operator=(Task&& other) noexcept {
        if (this != &other) {
            if (handle) handle.destroy();
            handle = other.handle;
            other.handle = nullptr;
        }
        return *this;
    }
    ~Task() { if (handle) handle.destroy(); }

    void set_opponent(std::coroutine_handle<> opponent) {
        if (handle) {
            handle.promise().opponent_handle = opponent;
        }
    }

    void resume() {
        if (handle && !handle.done()) {
            handle.resume();
        }
    }

    bool done() const { return handle && handle.done(); }
};

struct SwitchToOpponent {
    bool await_ready() const noexcept { return false; }
    std::coroutine_handle<> await_suspend(std::coroutine_handle<Task::promise_type> h) noexcept {
        h.promise().next_handle = h.promise().opponent_handle;

        return h.promise().opponent_handle;
    }
    void await_resume() noexcept {}
};


Task player_A() {
    for (int i = 1; i <= 3; ++i) {
        std::cout << "[Player A] Turn " << i << ". Transferring to B.\n";
        co_await SwitchToOpponent{};
        if (i < 3) {
            std::cout << "[Player A] Resumed by B.\n";
        }
    }
    std::cout << "[Player A] Finished.\n";
}

Task player_B() {
    for (int i = 1; i <= 3; ++i) {
        std::cout << "[Player B] Turn " << i << ". Transferring to A.\n";
        co_await SwitchToOpponent{};
        if (i < 3) {
            std::cout << "[Player B] Resumed by A.\n";
        }
    }
    std::cout << "[Player B] Finished.\n";
}

int main() {
    std::cout << "DEMO: Player A <-> Player B \n";

    Task coroutine_A = player_A();
    Task coroutine_B = player_B();

    coroutine_A.set_opponent(coroutine_B.handle);
    coroutine_B.set_opponent(coroutine_A.handle);

    std::coroutine_handle<> current = coroutine_A.handle;

    while (current && !current.done()) {
        std::cout << "\n[Scheduler] Resuming current coroutine.\n";

        current.resume();

        if (current.done()) {
            std::cout << "[Scheduler] Coroutine finished. Stopping loop.\n";
            break;
        }


        auto task_handle = std::coroutine_handle<Task::promise_type>::from_address(current.address());
        std::coroutine_handle<> next = task_handle.promise().next_handle;

        if (task_handle.done()) {
            std::cout << "[Scheduler] Coroutine finished, checking for final transfer\n";
            current = next;
        }
        else {
            current = next;
        }

        if (!current) {
            std::cout << "[Scheduler] No next coroutine handle found. Stopping.\n";
            break;
        }

        task_handle.promise().next_handle = nullptr;
    }

    std::cout << "\nAll coroutines finished\n";
    return 0;
}