#pragma once

#include <string>
namespace console {
void set_title(const std::string &title);
void print(const std::string &message);
bool is_ready();
// Writes what was printed so far to the guest edition's log file, before
// something stops the program. Does nothing in boiii.exe.
void flush();
} // namespace console
