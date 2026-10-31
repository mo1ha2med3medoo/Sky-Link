// Standalone benchmark: prints a JSON report to stdout.
//   visa_benchmark            full run (arrays up to 100K, graphs up to 10K nodes)
//   visa_benchmark --quick    small sizes (for a fast check)
//   visa_benchmark --out f    also write the JSON to file f
// Build in Release mode for meaningful numbers.
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>

#include "algorithms/benchmark.hpp"

int main(int argc, char** argv) {
  bool quick = false;
  std::string outPath;
  for (int i = 1; i < argc; ++i) {
    if (std::strcmp(argv[i], "--quick") == 0) quick = true;
    else if (std::strcmp(argv[i], "--out") == 0 && i + 1 < argc) outPath = argv[++i];
  }
  const std::string json = algo::bench::runBenchmarksJson(quick);
  std::cout << json;
  if (!outPath.empty()) {
    std::ofstream f(outPath, std::ios::binary);
    f << json;
    std::cerr << "Wrote " << outPath << "\n";
  }
  return 0;
}
