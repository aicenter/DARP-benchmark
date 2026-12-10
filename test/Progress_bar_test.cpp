/*
 * MIT License
 *
 * Copyright (c) 2026 Czech Technical University in Prague
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE. */
#include "gtest_wrapper.h"

#include <chrono>
#include <string>

#include "../src/progress_bar.h"

using namespace std::chrono_literals;

TEST(Progress_bar, duration_format) {
	EXPECT_EQ(progress_format::format_duration(42s), "42s");
	EXPECT_EQ(progress_format::format_duration(185s), "3m05s");
	EXPECT_EQ(progress_format::format_duration(7385s), "2h03m05s");
}

TEST(Progress_bar, remaining_time) {
	EXPECT_EQ(progress_format::format_remaining_time(0, 100, 10s), "");
	EXPECT_EQ(progress_format::format_remaining_time(25, 100, 10s), "30s");
	EXPECT_EQ(progress_format::format_remaining_time(100, 100, 10s), "0s");
}

TEST(Progress_bar, terminal_line_wide_terminal) {
	EXPECT_EQ(
		progress_format::terminal_line("Processing vehicles", 50, 200, 10s, 120),
		"Processing vehicles |#######.......................|  25% 50/200 [10s<30s]"
	);
}

TEST(Progress_bar, terminal_line_shrinks_bar) {
	EXPECT_EQ(
		progress_format::terminal_line("Processing vehicles", 50, 200, 10s, 60),
		"Processing vehicles |###...........|  25% 50/200 [10s<30s]"
	);
}

TEST(Progress_bar, terminal_line_drops_bar) {
	EXPECT_EQ(
		progress_format::terminal_line("Processing vehicles", 50, 200, 10s, 50),
		"Processing vehicles  25% 50/200 [10s<30s]"
	);
}

TEST(Progress_bar, terminal_line_truncates_message) {
	EXPECT_EQ(
		progress_format::terminal_line("Processing vehicles", 50, 200, 10s, 35),
		"Processi...  25% 50/200 [10s<30s]"
	);
}

TEST(Progress_bar, terminal_line_fits_any_width) {
	const std::string message = "Generating chaining possibilities for original plans";
	for (unsigned width = 3; width < 200; ++width) {
		// one column is taken by the space appended by barkeep and the last column stays empty
		EXPECT_LE(progress_format::terminal_line(message, 123456, 1000000, 4000s, width).size(), width - 2);
	}
}

TEST(Progress_bar, terminal_line_zero_total) {
	EXPECT_EQ(
		progress_format::terminal_line("Empty", 0, 0, 0s, 40),
		"Empty |################| 100% 0/0 [0s]"
	);
}

TEST(Progress_bar, log_line) {
	EXPECT_EQ(
		progress_format::log_line("Processing vehicles", 50, 200, 60s),
		"Processing vehicles: 50/200 (25%), elapsed 1m00s, remaining 3m00s"
	);
	EXPECT_EQ(
		progress_format::log_line("Processing vehicles", 0, 200, 60s),
		"Processing vehicles: 0/200 (0%), elapsed 1m00s"
	);
	EXPECT_EQ(
		progress_format::log_line("Processing vehicles", 200, 200, 90s),
		"Processing vehicles: 200/200 (100%), elapsed 1m30s"
	);
}
