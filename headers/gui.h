#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>

void gui_push_samples(const int16_t *iq_interleaved, size_t num_complex_samples);
void gui_run_loop(std::atomic<bool> &running);