#pragma once

#include <string>

// Text typed by players is cleaned before it is stored or sent on. Invalid
// UTF-8 and control characters are dropped, and text over the limit is cut
// between whole characters. Escaping for HTML is the browser's job.

// One line, without spaces at either end. May return an empty string.
std::string cleanLine(const std::string& raw, size_t maxChars);

// Keeps line breaks, tabs and all spacing.
std::string cleanBlock(const std::string& raw, size_t maxChars);

// A player name: one line of at most 16 characters.
std::string cleanName(const std::string& raw);
