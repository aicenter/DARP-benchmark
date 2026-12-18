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

#include <spdlog/spdlog.h>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace fs = std::filesystem;

void set_up_logger(const fs::path& directory_path);

/**
 * Holds back the messages logged before the log file exists, so that they can be written to the log file too.
 *
 * While an object of this class exists and set_up_logger() was not called, the messages with the info level or lower
 * logged to the default logger are stored instead of written. Warnings and errors are written as usual. Destroying
 * the object before set_up_logger() is called (e.g., by an exception) discards the stored messages.
 */
class Deferred_log {
public:
	Deferred_log();

	~Deferred_log();

	Deferred_log(const Deferred_log&) = delete;

	Deferred_log& operator=(const Deferred_log&) = delete;

	/**
	 * Logs the stored messages, i.e., writes them to the console and to the log file. To be called after
	 * set_up_logger().
	 */
	void write();

private:
	std::shared_ptr<spdlog::logger> previous_logger;

	std::shared_ptr<spdlog::logger> storing_logger;

	std::shared_ptr<std::vector<std::string>> messages;
};

/**
 * Logs a progress report. If the standard output is a terminal, the progress is displayed there by a progress bar,
 * so the report is logged to the log file only. Otherwise, it is logged as any other message.
 */
void log_progress(std::string_view report);
