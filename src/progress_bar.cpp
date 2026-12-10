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
#include "progress_bar.h"

#include <algorithm>
#include <ostream>

#include <barkeep/barkeep.h>
#include <fmt/format.h>

#include "console.h"
#include "logging.h"

namespace {

using Clock = std::chrono::steady_clock;

constexpr barkeep::Duration terminal_refresh_interval{0.2};

constexpr unsigned max_bar_width = 30;

constexpr unsigned min_bar_width = 10;

unsigned percent(const std::size_t progress, const std::size_t total) {
	return total == 0 ? 100 : static_cast<unsigned>(progress * 100 / total);
}

/**
 * Stream buffer that passes each flushed chunk to the console as a single write.
 */
class Console_buffer final: public std::stringbuf {
protected:
	int sync() override {
		console::write_progress(view());
		str("");
		return 0;
	}
};

}

namespace progress_format {

std::string format_duration(const std::chrono::seconds duration) {
	const auto total_seconds = duration.count();
	const auto hours = total_seconds / 3600;
	const auto minutes = total_seconds % 3600 / 60;
	const auto seconds = total_seconds % 60;
	if (hours > 0) {
		return fmt::format("{}h{:02}m{:02}s", hours, minutes, seconds);
	}
	if (minutes > 0) {
		return fmt::format("{}m{:02}s", minutes, seconds);
	}
	return fmt::format("{}s", seconds);
}

std::string format_remaining_time(
	const std::size_t progress,
	const std::size_t total,
	const std::chrono::seconds elapsed
) {
	if (progress == 0) {
		return "";
	}
	const double remaining_seconds
		= static_cast<double>(elapsed.count()) * static_cast<double>(total - progress) / static_cast<double>(progress);
	return format_duration(std::chrono::seconds{static_cast<std::chrono::seconds::rep>(remaining_seconds)});
}

std::string terminal_line(
	const std::string_view message,
	const std::size_t progress,
	const std::size_t total,
	const std::chrono::seconds elapsed,
	const unsigned terminal_width
) {
	const std::string remaining = format_remaining_time(progress, total, elapsed);
	const std::string numbers = fmt::format(
		"{:3}% {}/{} [{}{}]",
		percent(progress, total),
		progress,
		total,
		format_duration(elapsed),
		remaining.empty() || progress == total ? "" : "<" + remaining
	);

	// barkeep appends a space and the last column stays empty, because some terminals wrap the line when it is
	// written to
	const std::size_t available = terminal_width > 2 ? terminal_width - 2 : 0;

	// message, space, bar in brackets, space, numbers
	const std::size_t length_without_bar = message.size() + 1 + 2 + 1 + numbers.size();
	if (length_without_bar + min_bar_width <= available) {
		const std::size_t bar_width = std::min<std::size_t>(max_bar_width, available - length_without_bar);
		const std::size_t filled = total == 0 ? bar_width : bar_width * progress / total;
		return fmt::format(
			"{} |{}{}| {}",
			message,
			std::string(filled, '#'),
			std::string(bar_width - filled, '.'),
			numbers
		);
	}

	// message, space, numbers
	if (message.size() + 1 + numbers.size() <= available) {
		return fmt::format("{} {}", message, numbers);
	}

	constexpr std::string_view ellipsis = "...";
	if (numbers.size() + 1 + ellipsis.size() < available) {
		const std::size_t message_length = available - numbers.size() - 1 - ellipsis.size();
		return fmt::format("{}{} {}", message.substr(0, message_length), ellipsis, numbers);
	}
	return numbers.substr(0, available);
}

std::string log_line(
	const std::string_view message,
	const std::size_t progress,
	const std::size_t total,
	const std::chrono::seconds elapsed
) {
	const std::string remaining = format_remaining_time(progress, total, elapsed);
	return fmt::format(
		"{}: {}/{} ({}%), elapsed {}{}",
		message,
		progress,
		total,
		percent(progress, total),
		format_duration(elapsed),
		remaining.empty() || progress == total ? "" : ", remaining " + remaining
	);
}

}

/**
 * The display run by barkeep, which calls render_ from its thread: every terminal_refresh_interval on a terminal,
 * every log_interval otherwise.
 */
class Progress_bar::Display final: public barkeep::BaseDisplay {
public:
	Display(std::string message, const std::size_t total, const std::atomic<std::size_t>& progress):
		BaseDisplay(
			&out_stream,
			console::is_terminal() ? terminal_refresh_interval : barkeep::Duration{log_interval},
			"",
			"",
			!console::is_terminal()
		),
		message(std::move(message)),
		total(total),
		progress(progress),
		// without a terminal, the stream has no buffer, so everything barkeep writes to it is dropped
		out_stream(console::is_terminal() ? &console_buffer : nullptr),
		start_time(Clock::now()),
		last_log_time(start_time)
	{
		show();
	}

	~Display() override {
		finish();
	}

	void finish() {
		finishing = true;
		done();
	}

protected:
	long render_(bool /*redraw*/, const std::string& end) override {
		const std::size_t current_progress = std::min(progress.load(std::memory_order_relaxed), total);
		const auto now = Clock::now();
		const auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - start_time);

		if (console::is_terminal()) {
			out_stream << progress_format::terminal_line(message, current_progress, total, elapsed, console::width())
				<< end;
		}

		// the final state is logged only if the log already contains some report of this computation
		if (now - last_log_time >= log_interval || (finishing && logged)) {
			log_progress(progress_format::log_line(message, current_progress, total, elapsed));
			last_log_time = now;
			logged = true;
		}
		return 0;
	}

private:
	const std::string message;

	const std::size_t total;

	const std::atomic<std::size_t>& progress;

	Console_buffer console_buffer;

	std::ostream out_stream;

	const Clock::time_point start_time;

	Clock::time_point last_log_time;

	bool logged = false;

	std::atomic<bool> finishing{false};
};


Progress_bar::Progress_bar(std::string message, const std::size_t total):
	display(std::make_unique<Display>(std::move(message), total, progress))
{}

Progress_bar::~Progress_bar() = default;

void Progress_bar::finish() {
	display->finish();
}
