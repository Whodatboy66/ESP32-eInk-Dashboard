#pragma once
// A bounded sorted insert (build 92: one copy for the agenda, its merge, parcels, school holidays and
// the month's highlights). Plain C++, used on the PC too.

// Inserts item into out[0..n), which is sorted, keeping at most cap entries; before(a, b): a goes
// before b. An item equal to one already there goes after it (strict comparison: ties keep their
// order of arrival); one that would land at cap or later is dropped. Returns the new count.
template <typename T, typename Before>
inline int sortedInsert(T* out, int n, int cap, const T& item, Before before) {
  int pos = n;
  while (pos > 0 && before(item, out[pos - 1])) pos--;
  if (pos >= cap) return n;
  for (int j = (n < cap ? n : cap - 1); j > pos; j--) out[j] = out[j - 1];
  out[pos] = item;
  return n < cap ? n + 1 : n;
}
