// sort.h - two sorting algorithms written by us, used by the reports and compared in the benchmark.
#pragma once // include only once
#include "ds.h" // we sort our own DynArray

// Merge sort: always O(n log n) and stable (equal items keep their order), but needs O(n) extra memory.
template <typename T, typename Before> // Before is a function saying whether one item must come before another
void mergeSortRange(DynArray<T>& a, DynArray<T>& temp, int lo, int hi, Before before) { // sorts positions lo..hi-1
    if (hi - lo < 2) return; // zero or one item is already sorted (base case of the recursion)
    int mid = lo + (hi - lo) / 2; // split in half; written this way to avoid integer overflow
    mergeSortRange(a, temp, lo, mid, before); // sort the left half
    mergeSortRange(a, temp, mid, hi, before); // sort the right half
    int i = lo, j = mid; // one reading finger in each half
    for (int k = lo; k < hi; k++) { // fill the result position by position
        if (i < mid && (j >= hi || !before(a[j], a[i]))) temp[k] = a[i++]; // take left unless right is strictly earlier
        else temp[k] = a[j++]; // otherwise take from the right half
    } // end of merge
    for (int k = lo; k < hi; k++) a[k] = temp[k]; // copy the merged result back
} // end of mergeSortRange
template <typename T, typename Before> // same template parameters
void mergeSort(DynArray<T>& a, Before before) { // the friendly version callers use
    DynArray<T> temp = a; // one scratch array shared by all recursive calls
    mergeSortRange(a, temp, 0, a.size(), before); // sort everything
} // end of mergeSort

// Quick sort: O(n log n) on average, O(n^2) worst case, sorts in place (only recursion stack), not stable.
template <typename T, typename Before> // same template parameters
void quickSortRange(DynArray<T>& a, int lo, int hi, Before before) { // sorts positions lo..hi inclusive
    if (lo >= hi) return; // nothing to sort (base case)
    T pivot = a[lo + (hi - lo) / 2]; // middle pivot avoids the worst case on already-sorted input
    int i = lo, j = hi; // fingers moving inwards from both ends
    while (i <= j) { // until the fingers cross
        while (before(a[i], pivot)) i++; // skip items already on the correct (left) side
        while (before(pivot, a[j])) j--; // skip items already on the correct (right) side
        if (i <= j) { T t = a[i]; a[i] = a[j]; a[j] = t; i++; j--; } // swap the two misplaced items and move on
    } // end of partition
    quickSortRange(a, lo, j, before); // sort the left part
    quickSortRange(a, i, hi, before); // sort the right part
} // end of quickSortRange
template <typename T, typename Before> // same template parameters
void quickSort(DynArray<T>& a, Before before) { quickSortRange(a, 0, a.size() - 1, before); } // friendly version
