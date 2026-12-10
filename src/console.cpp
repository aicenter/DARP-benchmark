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
#include "console.h"

#include <cstdio>
#include <mutex>

#if defined(_WIN32)
	#define NOMINMAX
	#define WIN32_LEAN_AND_MEAN
	#include <windows.h>
#else
	#include <cstdlib>
	#include <sys/ioctl.h>
	#include <unistd.h>
#endif

namespace {

std::mutex console_mutex;

// true if the current line of the terminal holds a progress bar
bool progress_line_active = false;

constexpr std::string_view clear_line = "\r\033[K";

// width used when the terminal does not report its size
constexpr unsigned default_width = 80;

bool detect_terminal() {
#if defined(_WIN32)
	const HANDLE handle = GetStdHandle(STD_OUTPUT_HANDLE);
	DWORD mode = 0;
	if (!GetConsoleMode(handle, &mode)) {
		return false;
	}
	// the escape sequence that clears a line has to be enabled in the Windows console
	return SetConsoleMode(handle, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0;
#else
	if (!isatty(STDOUT_FILENO)) {
		return false;
	}
	const char* const term = std::getenv("TERM");
	return term != nullptr && std::string_view{term} != "dumb";
#endif
}

void write(const std::string_view text) {
	std::fwrite(text.data(), 1, text.size(), stdout);
}

}

namespace console {

bool is_terminal() {
	static const bool terminal = detect_terminal();
	return terminal;
}

unsigned width() {
	unsigned columns = 0;
#if defined(_WIN32)
	CONSOLE_SCREEN_BUFFER_INFO info;
	if (GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &info)) {
		columns = static_cast<unsigned>(info.srWindow.Right - info.srWindow.Left + 1);
	}
#else
	winsize size{};
	if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &size) == 0) {
		columns = size.ws_col;
	}
#endif
	return columns == 0 ? default_width : columns;
}

void write_log(const std::string_view text) {
	const std::lock_guard lock{console_mutex};
	if (progress_line_active) {
		write(clear_line);
		progress_line_active = false;
	}
	write(text);
}

void write_progress(const std::string_view text) {
	if (text.empty()) {
		return;
	}
	const std::lock_guard lock{console_mutex};
	write(text);
	std::fflush(stdout);
	progress_line_active = text.back() != '\n';
}

void flush() {
	const std::lock_guard lock{console_mutex};
	std::fflush(stdout);
}

}
