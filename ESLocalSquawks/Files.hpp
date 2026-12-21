#pragma once

#include <string>
#include <vector>

// Win32 helpers for finding the sector file EuroScope has loaded.
// Kept out of the squawk logic so that part stays testable without Windows.

namespace ESLocalSquawks
{

bool FileExists(const std::string& path);
std::string ReadTextFile(const std::string& path, std::size_t maxBytes);
std::string DirectoryOf(const std::string& path);
std::string ExecutableDirectory();
std::string WorkingDirectory();
std::string CommandLineProfile();
std::string RegistryProfile();
std::string NewestProfile(const std::string& directory);
bool SameFileTime(const std::string& path, unsigned long long stamp);
unsigned long long FileStamp(const std::string& path);

} // namespace ESLocalSquawks
