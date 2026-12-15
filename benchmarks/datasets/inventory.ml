// Reconcile inventory against the latest sensor readings.
int reconcile(int count, int limit) {
  int pending = 0;
  int index = 0;
  while (index < count) {
    /* Each entry contains the current and previous quantity. */
    int delta = current[index] - previous[index];
    if (delta != 0 && current[index] >= 0) {
      pending += delta;
      log("inventory changed\n", index, delta);
    } else {
      flags[index] |= 0x02;
    }
    index++;
  }
  if (pending > limit) return limit;
  return pending;
}
