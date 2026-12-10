/*
 * thread_local destructors for the PS5 title.
 *
 * libc++abi registers each thread_local destructor through
 * __cxa_thread_atexit_impl, which the RADV link recipe binds to
 * ps5___cxa_thread_atexit_impl. The SDK platform layer's version keeps a
 * per-thread list in a pthread key whose destructor runs it at thread exit,
 * but creates that key lazily, after emulated TLS has created its own, so the
 * objects were already freed when their destructors ran (see
 * create_key_early). The heap crashed in free at thread exit: after the first
 * save, and on boot once the default settings changed (2026-12-10). Defining
 * the function here keeps the platform's object out of the link.
 */
#include <pthread.h>
#include <stdbool.h>
#include <stdlib.h>

struct dtor_entry
{
    void (*destructor)(void*);
    void* object;
    struct dtor_entry* next;
};

static pthread_key_t g_key;
static pthread_once_t g_once = PTHREAD_ONCE_INIT;
static bool g_ready;

/* Runs and frees a list, then anything its destructors registered meanwhile. */
static void run_list(struct dtor_entry* entry)
{
    while (entry)
    {
        while (entry)
        {
            struct dtor_entry* next = entry->next;
            entry->destructor(entry->object);
            free(entry);
            entry = next;
        }
        entry = pthread_getspecific(g_key);
        pthread_setspecific(g_key, NULL);
    }
}

/* The key's destructor at thread exit. */
static void on_thread_exit(void* list)
{
    pthread_setspecific(g_key, NULL); /* this libc doesn't clear it for us */
    run_list(list);
}

/* exit() runs no key destructors: the exiting thread runs its own. */
static void on_process_exit(void)
{
    struct dtor_entry* list = pthread_getspecific(g_key);
    pthread_setspecific(g_key, NULL);
    run_list(list);
}

static void setup(void)
{
    g_ready = pthread_key_create(&g_key, on_thread_exit) == 0 && atexit(on_process_exit) == 0;
}

/* The title uses emulated TLS: thread_local objects live in blocks that
 * compiler-rt's emutls frees from its own pthread key's destructor. Key
 * destructors run in key order, and emutls creates its key at the first TLS
 * access, which always came before the first thread_local registered a
 * destructor. So emutls freed the objects and their C++ destructors then ran
 * on freed memory, corrupting the heap (the crashes in free at thread exit,
 * 2026-12-10). Creating this key before anything touches TLS gives it the
 * lower key, so the destructors run while the objects still exist. */
__attribute__((constructor(101))) static void create_key_early(void)
{
    pthread_once(&g_once, setup);
}

int ps5___cxa_thread_atexit_impl(void (*destructor)(void*), void* object, void* dso)
{
    (void)dso;
    pthread_once(&g_once, setup);
    if (!g_ready)
        return -1;

    struct dtor_entry* entry = malloc(sizeof(*entry));
    if (!entry)
        return -1;
    entry->destructor = destructor;
    entry->object = object;
    entry->next = pthread_getspecific(g_key);
    if (pthread_setspecific(g_key, entry) != 0)
    {
        free(entry);
        return -1;
    }
    return 0;
}
