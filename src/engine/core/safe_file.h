#pragma once
#include <filesystem>

// The file is there and cannot be read, as when a backup or an antivirus has it: waits for it up to a second. Who writes over a file after this
// loses what it had.
bool isLocked(const std::filesystem::path& file);

// Puts a file written aside in the place of the definitive one. What was there stays whole until the new one is on the disk, even if
// the power goes out.
bool settleFile(const std::filesystem::path& fresh, const std::filesystem::path& file);
