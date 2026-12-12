#include <engine/resource/ResourceCache.h>

#include <string>

#include <cstdio>

namespace {

int g_Failures = 0;

void Check(bool condition, const char* message) {
    if (!condition) {
        std::printf("FAIL: %s\n", message);
        ++g_Failures;
    }
}

struct Dummy {
    explicit Dummy(int value) : Value(value) {}

    int Value = 0;
};

void TestCacheDeduplicates() {
    using namespace engine;

    int factoryCalls = 0;
    ResourceCache<Dummy> cache([&factoryCalls](const std::string& key) {
        ++factoryCalls;
        return MakeRef<Dummy>(std::stoi(key));
    });

    Handle<Dummy> first = cache.Load("1");
    Handle<Dummy> second = cache.Load("1");

    Check(first.IsValid(), "first load is valid");
    Check(second.IsValid(), "second load is valid");
    Check(factoryCalls == 1, "loader runs once for the same key");
    Check(first.Get() == second.Get(), "same resource instance");
    Check(first.GetID() == second.GetID(), "same handle id");

    const auto& stats = cache.GetStats();
    Check(stats.Loads == 1, "one cache miss");
    Check(stats.Hits == 1, "one cache hit");
    Check(cache.GetResourceCount() == 1, "one cached resource");
    Check(cache.IsLoaded("1"), "key is tracked");

    Handle<Dummy> other = cache.Load("2");
    Check(other.IsValid() && other.Get()->Value == 2, "second key loads new resource");
    Check(factoryCalls == 2, "loader runs for new key");
    Check(cache.GetResourceCount() == 2, "two cached resources");
}

void TestReleaseInvalidatesHandles() {
    using namespace engine;

    int factoryCalls = 0;
    ResourceCache<Dummy> cache([&factoryCalls](const std::string& key) {
        ++factoryCalls;
        return MakeRef<Dummy>(std::stoi(key));
    });

    Handle<Dummy> first = cache.Load("1");
    Handle<Dummy> copy = first;
    Handle<Dummy> keep = cache.Load("2");

    Check(cache.Release(first), "release succeeds");
    Check(!first.IsValid(), "released handle is invalid");
    Check(!copy.IsValid(), "all copies become invalid");
    Check(keep.IsValid(), "unrelated resource stays valid");
    Check(cache.GetResourceCount() == 1, "released entry removed");
    Check(!cache.Release(first), "releasing twice is rejected");

    Handle<Dummy> reloaded = cache.Load("1");
    Check(reloaded.IsValid(), "reload after release works");
    Check(reloaded.GetID() != first.GetID(), "reload gets a new handle id");
    Check(factoryCalls == 3, "reload invokes loader again");
    Check(cache.GetKeys().size() == 2, "key list has two entries");

    cache.Clear();
    Check(!keep.IsValid() && !reloaded.IsValid(), "clear invalidates handles");
    Check(cache.GetResourceCount() == 0, "clear removes resources");
}

void TestFailureCases() {
    using namespace engine;

    ResourceCache<Dummy> failing([](const std::string&) { return Ref<Dummy>{}; });
    Handle<Dummy> missing = failing.Load("x");
    Check(!missing.IsValid(), "failed load returns invalid handle");
    Check(failing.GetResourceCount() == 0, "failed load is not cached");

    ResourceCache<Dummy> noLoader;
    Check(!noLoader.Load("x").IsValid(), "cache without loader fails safely");
}

} // namespace

int main() {
    TestCacheDeduplicates();
    TestReleaseInvalidatesHandles();
    TestFailureCases();

    if (g_Failures == 0) {
        std::printf("ResourceTests: all passed\n");
        return 0;
    }

    std::printf("ResourceTests: %d failure(s)\n", g_Failures);
    return 1;
}
