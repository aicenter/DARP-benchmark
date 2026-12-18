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
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>
#include "spdlog/sinks/base_sink.h"
#include "spdlog/sinks/basic_file_sink.h"

#include "console.h"
#include "logging.h"


namespace {

/**
 * Sink that writes to the standard output without breaking a displayed progress bar.
 */
class Console_sink final: public spdlog::sinks::base_sink<std::mutex> {
protected:
	void sink_it_(const spdlog::details::log_msg& msg) override {
		spdlog::memory_buf_t formatted;
		formatter_->format(msg, formatted);
		console::write_log(std::string_view{formatted.data(), formatted.size()});
	}

	void flush_() override {
		console::flush();
	}
};

/**
 * Sink that stores the messages up to the info level and passes the more severe ones to another logger.
 */
class Storing_sink final: public spdlog::sinks::base_sink<std::mutex> {
public:
	Storing_sink(std::shared_ptr<std::vector<std::string>> messages, std::shared_ptr<spdlog::logger> severe_logger):
		messages(std::move(messages)), severe_logger(std::move(severe_logger)) {}

protected:
	void sink_it_(const spdlog::details::log_msg& msg) override {
		if(msg.level > spdlog::level::info) {
			severe_logger->log(msg.level, msg.payload);
		}
		else {
			messages->emplace_back(msg.payload.data(), msg.payload.size());
		}
	}

	void flush_() override {
		severe_logger->flush();
	}

private:
	std::shared_ptr<std::vector<std::string>> messages;

	std::shared_ptr<spdlog::logger> severe_logger;
};

// logger that writes to the log file only
std::shared_ptr<spdlog::logger> file_logger;

}


void set_up_logger(const fs::path& directory_path) {
	// the sinks are thread safe, because progress reports are logged from the thread of the progress bar
	const auto console_sink = std::make_shared<Console_sink>();
	console_sink->set_level(spdlog::level::info);

	const std::string log_filepath = fmt::format("{}/log.txt", directory_path.string());
	auto file_sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(log_filepath, true);

	std::initializer_list<spdlog::sink_ptr> sink_list{console_sink, file_sink};
	const auto logger = std::make_shared<spdlog::logger>("DARP Benchmark logger", sink_list);
	logger->set_level(spdlog::level::debug);

	file_logger = std::make_shared<spdlog::logger>("DARP Benchmark logger", file_sink);

	spdlog::set_default_logger(logger);
	spdlog::flush_every(std::chrono::seconds(3));

	spdlog::info("setting up file logging to {}", log_filepath);
}

Deferred_log::Deferred_log():
	previous_logger(spdlog::default_logger()), messages(std::make_shared<std::vector<std::string>>()) {
	storing_logger = std::make_shared<spdlog::logger>(
		"deferred log", std::make_shared<Storing_sink>(messages, previous_logger)
	);
	spdlog::set_default_logger(storing_logger);
}

Deferred_log::~Deferred_log() {
	// not if the logger was replaced in the meantime (set_up_logger)
	if(spdlog::default_logger() == storing_logger) {
		spdlog::set_default_logger(previous_logger);
	}
}

void Deferred_log::write() {
	for(const auto& message: *messages) {
		spdlog::info(message);
	}
	messages->clear();
}

void log_progress(const std::string_view report) {
	if (!console::is_terminal()) {
		spdlog::info(report);
	}
	else if (file_logger) {
		file_logger->info(report);
	}
}
