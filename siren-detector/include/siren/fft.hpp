#pragma once
#include <complex>
#include <cstddef>
#include <vector>

namespace siren {

bool is_pow2(std::size_t n);

// In-place iterative radix-2 FFT. Size must be a power of two.
void fft(std::vector<std::complex<double>>& a);

}  // namespace siren
