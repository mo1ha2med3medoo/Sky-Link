# Algorithms

All algorithms are written by hand in `backend/src/algorithms` (header-only, no dependency on HTTP or the
database). The tests compare them with the C++ standard library only as an oracle; the application never
calls `std::sort`, `std::binary_search`, `std::lower_bound` or any library graph function.

| File | Contents |
|---|---|
| `sorting.hpp` | `mergeSort`, `quickSort` |
| `searching.hpp` | `lowerBound`, `upperBound`, `binarySearch`, `lowerBoundBy`, `linearSearch`, `linearFindIf`, `PrefixIndex` |
| `text.hpp` | UTF-8 decoding, `normalize` (English + Arabic), `tokenize` |
| `graph.hpp` | `Graph`, `MinHeap`, `dijkstra`, `nearestWithPredicate` |
| `benchmark.hpp/.cpp` | timing of every algorithm, JSON output |

## Sorting
| Algorithm | Time | Extra space | Stable | Notes |
|---|---|---|---|---|
| Merge sort | O(n log n) always | O(n) | yes | Insertion sort for ranges of 16 or fewer; skips the merge if the halves are already ordered. |
| Quick sort | O(n log n) average, O(n log n) worst case | O(log n) | no | Median-of-three pivot, 3-way partition (fast with many equal keys), recursion on the smaller side. If recursion gets too deep it falls back to merge sort, so adversarial input cannot cause O(n^2). |

**Where used:** visa results by fee / processing time / earliest appointment, centers by distance,
admin booking lists, and the support ticket queue (priority then waiting time). Merge sort is used where
equal items must keep their order (for example tickets with the same priority stay in arrival order).

## Searching
| Algorithm | Time | Notes |
|---|---|---|
| Binary search (`lowerBound`, `upperBound`, `binarySearch`) | O(log n) | On sorted data. `binarySearch` returns the first occurrence. Accepts a custom comparator. |
| `lowerBoundBy` | O(log n) | Binary search by a key: "first slot on or after a date". |
| Linear search (`linearSearch`, `linearFindIf`) | O(n) | Unsorted or filtered fields. |
| `PrefixIndex::findPrefix` | O(log n + m) | Entries are sorted once (merge sort, O(n log n)); binary search finds the first candidate, then the m matches are read in order. |
| `PrefixIndex::findKeywords` | O(n * L) | Every query word must be the start of a word in the name ("arab" finds "Saudi Arabia"). |

Names are normalized first: case-insensitive; Arabic diacritics and tatweel removed; أ/إ/آ/ٱ become ا;
ى becomes ي; ة becomes ه; Arabic digits become ASCII. One id can have several texts (English and Arabic).

**Where used:** country and visa lookup by name, booking-reference lookup, first free slot on or after a date,
and the chatbot's retrieval step (finding the facts to give the model).

## Shortest path
| Algorithm | Time | Space |
|---|---|---|
| Dijkstra with a binary heap (lazy deletion) | O((V + E) log V) | O(V + E) |
| `nearestWithPredicate` | O((V + E) log V) worst case, stops after k matches | O(V + E) |

Weights must be finite and >= 0 (checked in `Graph::addEdge`). Several sources can start at distance 0
(a city can have more than one center). Ties are broken by node index, so results are deterministic.

**Where used:** "nearest center with a free slot". The graph nodes are the application centers and the edges
are travel minutes (`CenterConnections`). The predicate is "this center has a free slot for the chosen visa
type"; the search expands outward from the user's city and stops at the first 3 matches, returning the path
and route time for each. The demo seed fills the next 7 days of Tourist slots at the Cairo and Giza centers so
the answer for a Cairo user is a farther center or a later date.

## Tests and benchmark
```powershell
cd backend
cmake --build --preset default
ctest --test-dir build --output-on-failure        # 38 tests
.\build\tests\visa_benchmark.exe --quick          # JSON report (Debug build: numbers are not meaningful)
```
For meaningful benchmark numbers build Release in a separate folder:
```powershell
cmake -S . -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-windows -DCMAKE_CXX_COMPILER=cl
cmake --build build-release --target visa_benchmark
.\build-release\tests\visa_benchmark.exe --out benchmark.json
```
