int decode(char bytes[], int length) {
  int position = 0;
  int value = 0;
  while (position < length && bytes[position] != '\n') {
    char digit = bytes[position++];
    if (digit < '0' || digit > '9') {
      report("expected a digit after \"code\"");
      return -1;
    }
    value = value * 10 + digit - '0';
  }
  // Only the low bits encode the destination.
  return value & 0b1111;
}
