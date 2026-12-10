// Force-included into every C++ file of the PS5 runtime build.
//
// The PS5 payload SDK ships libc++ 18, which predates std::atomic_ref (added in
// libc++ 19). This is a minimal stand-in covering what MarathonRecomp uses,
// built on the compiler's __atomic builtins.
#pragma once

// FreeBSD's <sys/_null.h> makes NULL nullptr in C++11 and later, and the game
// code uses NULL as an integer zero (as MSVC, GCC and clang's own stddef.h
// allow). Define it the usual way first; _null.h keeps an existing NULL.
#if defined(__cplusplus) && defined(__PROSPERO__)
#include <stddef.h>
#undef NULL
#define NULL __null
#endif

#if defined(__cplusplus) && defined(__PROSPERO__) && !defined(__cpp_lib_atomic_ref)

#include <atomic>
#include <thread>
#include <type_traits>

namespace std {

template <class T>
class atomic_ref {
    static_assert(is_trivially_copyable_v<T>, "atomic_ref requires a trivially copyable type");
    T* ptr_;

    static constexpr int order(memory_order m) {
        switch (m) {
            case memory_order_relaxed: return __ATOMIC_RELAXED;
            case memory_order_consume: return __ATOMIC_CONSUME;
            case memory_order_acquire: return __ATOMIC_ACQUIRE;
            case memory_order_release: return __ATOMIC_RELEASE;
            case memory_order_acq_rel: return __ATOMIC_ACQ_REL;
            default:                   return __ATOMIC_SEQ_CST;
        }
    }
    static constexpr int failure_order(memory_order m) {
        // Failure ordering may not be release/acq_rel.
        if (m == memory_order_acq_rel) return __ATOMIC_ACQUIRE;
        if (m == memory_order_release) return __ATOMIC_RELAXED;
        return order(m);
    }

public:
    using value_type = T;
    static constexpr bool is_always_lock_free = __atomic_always_lock_free(sizeof(T), 0);

    explicit atomic_ref(T& obj) noexcept : ptr_(&obj) {}
    atomic_ref(const atomic_ref&) noexcept = default;
    atomic_ref& operator=(const atomic_ref&) = delete;

    T load(memory_order m = memory_order_seq_cst) const noexcept {
        T v;
        __atomic_load(ptr_, &v, order(m));
        return v;
    }
    void store(T v, memory_order m = memory_order_seq_cst) const noexcept {
        __atomic_store(ptr_, &v, order(m));
    }
    operator T() const noexcept { return load(); }
    T operator=(T v) const noexcept { store(v); return v; }

    T exchange(T v, memory_order m = memory_order_seq_cst) const noexcept {
        T old;
        __atomic_exchange(ptr_, &v, &old, order(m));
        return old;
    }
    bool compare_exchange_weak(T& expected, T desired, memory_order m = memory_order_seq_cst) const noexcept {
        return __atomic_compare_exchange(ptr_, &expected, &desired, true, order(m), failure_order(m));
    }
    bool compare_exchange_strong(T& expected, T desired, memory_order m = memory_order_seq_cst) const noexcept {
        return __atomic_compare_exchange(ptr_, &expected, &desired, false, order(m), failure_order(m));
    }

    template <class U = T, enable_if_t<is_integral_v<U>, int> = 0>
    T fetch_add(T v, memory_order m = memory_order_seq_cst) const noexcept { return __atomic_fetch_add(ptr_, v, order(m)); }
    template <class U = T, enable_if_t<is_integral_v<U>, int> = 0>
    T fetch_sub(T v, memory_order m = memory_order_seq_cst) const noexcept { return __atomic_fetch_sub(ptr_, v, order(m)); }

    // TODO(ps5): futex-style wait. Spin + yield is correct but burns CPU while blocked.
    void wait(T old, memory_order m = memory_order_seq_cst) const noexcept {
        while (__builtin_memcmp(&old, ptr_, sizeof(T)) == 0 && [&] { T cur = load(m); return __builtin_memcmp(&cur, &old, sizeof(T)) == 0; }())
            this_thread::yield();
    }
    void notify_one() const noexcept {}
    void notify_all() const noexcept {}
};

template <class T>
atomic_ref(T&) -> atomic_ref<T>;

} // namespace std

#endif
