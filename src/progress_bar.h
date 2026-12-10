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
#pragma once

#include <atomic>
#include <chrono>
#include <cstddef>
#include <memory>
#include <string>
#include <string_view>

/**
 * Progress of a long computation, reported in a way that fits the output:
 * - if the standard output is a terminal, a progress bar is redrawn on a single line that never exceeds the terminal
 * width. Log messages are printed above the bar.
 * - otherwise (file, pipe), there is no bar. Instead, the progress is logged once per log_interval.
 *
 * In both cases, the progress is logged to the log file once per log_interval, so computations shorter than the
 * interval leave no trace in the logs.
 *
 * The progress is reported from a background thread that only reads the counter, so reporting the progress from
 * the computation is cheap and safe from any thread.
 */
class Progress_bar {
public:
	static constexpr std::chrono::seconds log_interval{60};

	/**
	 * Starts the reporting.
	 * @param message short description of the computation
	 * @param total number of steps of the computation
	 */
	Progress_bar(std::string message, std::size_t total);

	/**
	 * Finishes the reporting, if not finished already.
	 */
	~Progress_bar();

	Progress_bar(const Progress_bar&) = delete;

	Progress_bar& operator=(const Progress_bar&) = delete;

	/**
	 * Reports one finished step.
	 */
	void tick() noexcept {
		progress.fetch_add(1, std::memory_order_relaxed);
	}

	/**
	 * Reports the number of steps finished so far.
	 */
	void set_progress(const std::size_t finished_steps) noexcept {
		progress.store(finished_steps, std::memory_order_relaxed);
	}

	/**
	 * Stops the reporting. On a terminal, the final state of the bar stays displayed and the output continues
	 * on the next line.
	 */
	void finish();

private:
	class Display;

	std::atomic<std::size_t> progress{0};

	std::unique_ptr<Display> display;
};

/**
 * Formatting of the progress reports.
 */
namespace progress_format {

/**
 * Formats a duration as e.g. 42s, 3m05s or 2h03m05s.
 */
std::string format_duration(std::chrono::seconds duration);

/**
 * Estimates the remaining time from the elapsed time and the progress. Empty if no step is finished yet.
 */
std::string format_remaining_time(std::size_t progress, std::size_t total, std::chrono::seconds elapsed);

/**
 * Progress bar for a terminal. The line is always shorter than the terminal width: on a narrow terminal the bar is
 * shrunk first, then dropped, and finally the message is truncated.
 */
std::string terminal_line(
	std::string_view message,
	std::size_t progress,
	std::size_t total,
	std::chrono::seconds elapsed,
	unsigned terminal_width
);

/**
 * Progress report for a log.
 */
std::string log_line(std::string_view message, std::size_t progress, std::size_t total, std::chrono::seconds elapsed);

}
