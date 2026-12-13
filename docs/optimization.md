# Storage and recognition costs

The result owns one string and a contiguous vector of records. Each record contains an enum and two 32-bit integers. On the measured GCC build each record occupies 12 bytes. Offsets keep copies and moves independent of the original string address. Reacquire borrowed spans and views after moving a result.

Pass an expected token count including EOF as the fourth argument to scan to reserve capacity. The default lets the vector grow. Byte length alone is a poor predictor of token density. A long comment yields one EOF while a sequence of punctuation can emit one record per byte. A known count lets the vector use one allocation, which limits the case for adding an arena to this path. The benchmark measures the idealized exact-count case separately.

For aggregate analysis, count takes a const string reference, error mode and backend and returns token, keyword and diagnostic counts. The scanner specializes the same loop at compile time to omit token storage and diagnostic rendering. Counts include EOF. The scalar keyword lookup compares complete views against the configured vocabulary without allocating per word. Lookup time grows linearly with vocabulary size. The default has four entries.

The DFA spends 16 KiB on byte transitions. SIMD only loads complete blocks. Short identifiers take the byte tail. Neither choice guarantees a throughput improvement on a particular source distribution. See the [storage ablation and workload measurements](../research/README.md).
