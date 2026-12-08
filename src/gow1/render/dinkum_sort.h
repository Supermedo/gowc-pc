// SuperMedo God of War Collection PC - the Dinkumware std::sort the game instantiates out of line (// render/). Like dinkum_vector.h: the algorithm is written once here and every PS3 copy is a small typed
// function tagged with its address (shader_vectors.cpp) that runs it with that type's policy.
//
// This library's sort is the introsort of <algorithm>: _Sort(first, last, ideal) partitions while more than
// _ISORT_MAX (32) elements are left and the ideal count lasts (ideal /= 2, ideal += ideal / 2 per level,
// recursing into the smaller side), falls back to make_heap + sort_heap when the ideal count runs out, and
// finishes runs of 2..32 with an insertion sort that moves each element into place with std::rotate (the
// gcd-cycle _Rotate for random-access iterators), not with copy_backward. The pivot is a median of three
// (median of nine above 40 elements), then _Unguarded_partition gathers the run of elements equal to it.
//
// A policy P names the comparison and the parts a type's copy keeps out of line:
//   static bool less(const T& a, const T& b);
//   static void swap(T* a, T* b);                                   std::iter_swap
//   static void rotate(T* first, T* mid, T* last);                  std::rotate
//   static void adjust_heap(T* first, s32 hole, s32 bottom, T val); _Adjust_heap (val by value)
//   static SortRange<T> partition(T* first, T* last);               _Unguarded_partition
//   static void sort(T* first, T* last, s32 ideal);                 _Sort (the recursion)
// SortOps<T, Less> supplies inline versions of all of them; a typed policy derives from it and replaces
// the ones the PS3 code calls out of line. Element copies, assignments and destructions happen in the
// library's order (by-value parameters included), since for some types (vectors inside) they allocate.
#pragma once
#include "gowc/types.h"

namespace gowc::render::dinkum {

template <class T>
struct SortRange {   // pair<T*, T*>: the run equal to the pivot
    T* first;
    T* last;
};

// iter_swap(a, b): tmp = *a, *a = *b, *b = tmp
template <class T>
void swap_values(T* a, T* b) {
    T tmp = *a;
    *a = *b;
    *b = tmp;
}

// _Rotate(first, mid, last): the gcd cycles, each started from first + factor going down
template <class T>
void rotate(T* first, T* mid, T* last) {
    if (first == mid || mid == last) return;
    const s32 shift = s32(mid - first);
    const s32 count = s32(last - first);
    s32 factor = count;
    for (s32 tmp = shift; tmp != 0;) {
        const s32 tmp2 = factor % tmp;
        factor = tmp;
        tmp = tmp2;
    }
    if (factor < count) {
        for (; 0 < factor; --factor) {
            T* hole = first + factor;
            T* next = hole;
            T holeval = *hole;
            T* next1 = next + shift == last ? first : next + shift;
            while (next1 != hole) {
                *next = *next1;
                next = next1;
                next1 = shift < s32(last - next1) ? next1 + shift : first + (shift - s32(last - next1));
            }
            *next = holeval;
        }
    }
}

// _Push_heap(first, hole, top, val)
template <class P, class T>
void push_heap(T* first, s32 hole, s32 top, T val) {
    for (s32 idx = (hole - 1) / 2; top < hole && P::less(first[idx], val); idx = (hole - 1) / 2) {
        first[hole] = first[idx];
        hole = idx;
    }
    first[hole] = val;
}

// _Adjust_heap(first, hole, bottom, val): the hole down to the bottom along the larger children, then val
// pushed back up
template <class P, class T>
void adjust_heap(T* first, s32 hole, s32 bottom, T val) {
    const s32 top = hole;
    s32 idx = 2 * hole + 2;
    for (; idx < bottom; idx = 2 * idx + 2) {
        if (P::less(first[idx], first[idx - 1])) --idx;
        first[hole] = first[idx];
        hole = idx;
    }
    if (idx == bottom) {
        first[hole] = first[bottom - 1];
        hole = bottom - 1;
    }
    push_heap<P>(first, hole, top, val);
}

// make_heap: the top half re-heaped from the bottom up, each with a copy of its element
template <class P, class T>
void make_heap(T* first, T* last) {
    const s32 bottom = s32(last - first);
    for (s32 hole = bottom / 2; 0 < hole;) {
        --hole;
        P::adjust_heap(first, hole, bottom, T(first[hole]));
    }
}

// _Pop_heap(first, last, dest, val): the top to dest, val (a copy of the old dest) re-heaped
template <class P, class T>
void pop_heap(T* first, T* last, T* dest, T val) {
    *dest = *first;
    P::adjust_heap(first, 0, s32(last - first), val);
}

// sort_heap: pop_heap down to one element
template <class P, class T>
void sort_heap(T* first, T* last) {
    for (; 1 < last - first; --last) pop_heap<P>(first, last - 1, last - 1, T(*(last - 1)));
}

// _Med3 / _Median: the median to mid (of nine above 40 elements)
template <class P, class T>
void med3(T* first, T* mid, T* last) {
    if (P::less(*mid, *first)) P::swap(mid, first);
    if (P::less(*last, *mid)) P::swap(last, mid);
    if (P::less(*mid, *first)) P::swap(mid, first);
}
template <class P, class T>
void median(T* first, T* mid, T* last) {
    if (40 < last - first) {
        const s32 step = s32(last - first + 1) / 8;
        med3<P>(first, first + step, first + 2 * step);
        med3<P>(mid - step, mid, mid + step);
        med3<P>(last - 2 * step, last - step, last);
        med3<P>(first + step, mid, last - step);
    } else {
        med3<P>(first, mid, last);
    }
}

// _Unguarded_partition(first, last): [less | equal to the pivot | greater]; returns the equal run
template <class P, class T>
SortRange<T> unguarded_partition(T* first, T* last) {
    T* mid = first + s32(last - first) / 2;
    median<P>(first, mid, last - 1);
    T* pfirst = mid;
    T* plast = pfirst + 1;
    while (first < pfirst && !P::less(*(pfirst - 1), *pfirst) && !P::less(*pfirst, *(pfirst - 1))) --pfirst;
    while (plast < last && !P::less(*plast, *pfirst) && !P::less(*pfirst, *plast)) ++plast;

    T* gfirst = plast;
    T* glast = pfirst;
    for (;;) {
        for (; gfirst < last; ++gfirst) {
            if (P::less(*pfirst, *gfirst)) {
            } else if (P::less(*gfirst, *pfirst)) {
                break;
            } else {
                P::swap(plast++, gfirst);
            }
        }
        for (; first < glast; --glast) {
            if (P::less(*(glast - 1), *pfirst)) {
            } else if (P::less(*pfirst, *(glast - 1))) {
                break;
            } else {
                P::swap(--pfirst, glast - 1);
            }
        }
        if (glast == first && gfirst == last) return {pfirst, plast};

        if (glast == first) {   // no room at the bottom: the pivot run moves up
            if (plast != gfirst) P::swap(pfirst, plast);
            ++plast;
            P::swap(pfirst++, gfirst++);
        } else if (gfirst == last) {   // no room at the top: the pivot run moves down
            if (--glast != --pfirst) P::swap(glast, pfirst);
            P::swap(pfirst, --plast);
        } else {
            P::swap(gfirst++, --glast);
        }
    }
}

// _Insertion_sort: each element rotated into place (before first, or after the last element not greater)
template <class P, class T>
void insertion_sort(T* first, T* last) {
    if (first == last) return;
    for (T* next = first; ++next != last;) {
        if (P::less(*next, *first)) {
            P::rotate(first, next, next + 1);
        } else if (P::less(*next, *(next - 1))) {
            T* hole = next - 1;
            while (P::less(*next, *(hole - 1))) --hole;
            P::rotate(hole, next, next + 1);
        }
    }
}

// _Sort(first, last, ideal)
template <class P, class T>
void sort(T* first, T* last, s32 ideal) {
    s32 count;
    while (32 < (count = s32(last - first)) && 0 < ideal) {
        const SortRange<T> mid = P::partition(first, last);
        ideal /= 2;
        ideal += ideal / 2;
        if (mid.first - first < last - mid.last) {
            P::sort(first, mid.first, ideal);
            first = mid.last;
        } else {
            P::sort(mid.last, last, ideal);
            last = mid.first;
        }
    }
    if (32 < count) {
        make_heap<P>(first, last);
        sort_heap<P>(first, last);
    } else if (1 < count) {
        insertion_sort<P>(first, last);
    }
}

// every part inline (Self = the policy deriving from this, Less a functor type); a typed policy hides the
// members its PS3 copy calls out of line
template <class Self, class T, class Less>
struct SortOps {
    static bool less(const T& a, const T& b) { return Less{}(a, b); }
    static void swap(T* a, T* b) { swap_values(a, b); }
    static void rotate(T* first, T* mid, T* last) { dinkum::rotate(first, mid, last); }
    static void adjust_heap(T* first, s32 hole, s32 bottom, T val) { dinkum::adjust_heap<Self>(first, hole, bottom, val); }
    static SortRange<T> partition(T* first, T* last) { return unguarded_partition<Self>(first, last); }
    static void sort(T* first, T* last, s32 ideal) { dinkum::sort<Self>(first, last, ideal); }
};

// the comparison every shader-parameter sort uses: the first word (the name hash), unsigned
struct HashLess {
    template <class T>
    bool operator()(const T& a, const T& b) const { return u32(a.hash) < u32(b.hash); }
};

}  // namespace gowc::render::dinkum
