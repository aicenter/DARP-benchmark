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

#include <string_view>

/**
 * The single place that writes to the standard output while a progress bar may be displayed. Both the log messages
 * and the progress bar go through it, so that they never end up on the same line.
 */
namespace console {

/**
 * True if the standard output is a terminal that can redraw a line. False for files, pipes and dumb terminals.
 */
bool is_terminal();

/**
 * Width of the terminal in columns.
 */
unsigned width();

/**
 * Writes a log text. If a progress bar occupies the current line, the line is cleared first. The progress bar is
 * redrawn below the log text on its next refresh.
 */
void write_log(std::string_view text);

/**
 * Writes the text of a progress bar. A text that does not end with a new line leaves the progress bar on the
 * current line.
 */
void write_progress(std::string_view text);

void flush();

}
