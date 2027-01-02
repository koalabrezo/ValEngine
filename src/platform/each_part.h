// The same work on several processors at once, and back when all of it is done.
#pragma once
#ifdef __APPLE__
#include <dispatch/dispatch.h>

template <class It, class Work> void eachPart(It from, It until, Work work) {
    dispatch_apply(size_t(until - from), DISPATCH_APPLY_AUTO, ^(size_t i) { work(from[ptrdiff_t(i)]); });
}
#else
#include <algorithm>
#include <execution>

template <class It, class Work> void eachPart(It from, It until, Work work) { std::for_each(std::execution::par, from, until, work); }
#endif
