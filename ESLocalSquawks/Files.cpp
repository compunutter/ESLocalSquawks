#include "Files.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

namespace ESLocalSquawks
{
namespace
{

std::string Trim(const std::string& text)
{
	std::size_t begin = 0;
	while (begin < text.size() && std::isspace(static_cast<unsigned char>(text[begin])))
		++begin;
	std::size_t end = text.size();
	while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1])))
		--end;
	return text.substr(begin, end - begin);
}

bool EndsWithProfile(const std::string& text)
{
	if (text.size() < 4)
		return false;
	const char* tail = text.c_str() + text.size() - 4;
	return (tail[0] == '.' )
		&& (tail[1] == 'p' || tail[1] == 'P')
		&& (tail[2] == 'r' || tail[2] == 'R')
		&& (tail[3] == 'f' || tail[3] == 'F');
}

std::string FirstProfileToken(const char* command)
{
	if (command == NULL)
		return std::string();

	bool quote = false;
	bool first = true;
	std::string token;
	for (const char* cursor = command; ; ++cursor)
	{
		const char character = *cursor;
		const bool end = character == '\0';
		if (!end && character == '"')
		{
			quote = !quote;
			continue;
		}
		if (!end && (quote || (character != ' ' && character != '\t')))
		{
			token.push_back(character);
			continue;
		}
		if (!token.empty())
		{
			if (!first && EndsWithProfile(token))
				return token;
			first = false;
			token.clear();
		}
		if (end)
			break;
	}
	return std::string();
}

std::string QueryProfileKey(HKEY key)
{
	static const char* names[] = {
		"LastProfile",
		"Profile",
		"LastProfileFile",
		"LastUsedProfile",
		"ProfileFile"
	};
	char buffer[1024];
	DWORD type = 0;
	DWORD size = 0;
	for (int i = 0; i < 5; ++i)
	{
		size = sizeof(buffer);
		type = 0;
		if (RegQueryValueExA(key, names[i], NULL, &type, reinterpret_cast<LPBYTE>(buffer), &size) != ERROR_SUCCESS)
			continue;
		if (type != REG_SZ || size < 5)
			continue;
		buffer[sizeof(buffer) - 1] = '\0';
		const std::string value = Trim(buffer);
		if (EndsWithProfile(value))
			return value;
	}

	DWORD index = 0;
	char name[256];
	while (index < 64)
	{
		DWORD nameSize = sizeof(name);
		size = sizeof(buffer);
		type = 0;
		const LONG result = RegEnumValueA(
			key,
			index,
			name,
			&nameSize,
			NULL,
			&type,
			reinterpret_cast<LPBYTE>(buffer),
			&size);
		if (result != ERROR_SUCCESS)
			break;
		++index;
		if (type != REG_SZ || size < 5 || size >= sizeof(buffer))
			continue;
		buffer[size] = '\0';
		const std::string value = Trim(buffer);
		if (EndsWithProfile(value) && FileExists(value))
			return value;
	}
	return std::string();
}

} // namespace

bool FileExists(const std::string& path)
{
	if (path.empty())
		return false;
	const DWORD attributes = GetFileAttributesA(path.c_str());
	if (attributes == INVALID_FILE_ATTRIBUTES)
		return false;
	return (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

std::string ReadTextFile(const std::string& path, std::size_t maxBytes)
{
	std::ifstream input(path.c_str(), std::ios::in | std::ios::binary);
	if (!input)
		return std::string();
	std::ostringstream buffer;
	buffer << input.rdbuf();
	std::string text = buffer.str();
	if (text.size() > maxBytes)
		text.resize(maxBytes);
	return text;
}

std::string DirectoryOf(const std::string& path)
{
	const std::size_t slash = path.find_last_of("\\/");
	if (slash == std::string::npos)
		return std::string();
	return path.substr(0, slash);
}

std::string ExecutableDirectory()
{
	char path[1024];
	const DWORD length = GetModuleFileNameA(NULL, path, sizeof(path));
	if (length == 0 || length >= sizeof(path))
		return std::string();
	return DirectoryOf(path);
}

std::string WorkingDirectory()
{
	char path[1024];
	const DWORD length = GetCurrentDirectoryA(sizeof(path), path);
	if (length == 0 || length >= sizeof(path))
		return std::string();
	return path;
}

std::string CommandLineProfile()
{
	return FirstProfileToken(GetCommandLineA());
}

std::string RegistryProfile()
{
	static const char* keys[] = {
		"Software\\EuroScope",
		"Software\\EuroScope\\EuroScope",
		"Software\\VATSIM\\EuroScope"
	};
	for (int i = 0; i < 3; ++i)
	{
		HKEY key = NULL;
		if (RegOpenKeyExA(HKEY_CURRENT_USER, keys[i], 0, KEY_READ | KEY_WOW64_32KEY, &key) != ERROR_SUCCESS)
			continue;
		const std::string value = QueryProfileKey(key);
		RegCloseKey(key);
		if (!value.empty())
			return value;
	}
	return std::string();
}

std::string NewestProfile(const std::string& directory)
{
	if (directory.empty())
		return std::string();
	const std::string pattern = directory + "\\*.prf";
	WIN32_FIND_DATAA found;
	HANDLE handle = FindFirstFileA(pattern.c_str(), &found);
	if (handle == INVALID_HANDLE_VALUE)
		return std::string();

	std::string bestName;
	unsigned long long bestStamp = 0;
	do
	{
		if (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
			continue;
		const unsigned long long stamp =
			(static_cast<unsigned long long>(found.ftLastWriteTime.dwHighDateTime) << 32)
			| found.ftLastWriteTime.dwLowDateTime;
		if (bestName.empty() || stamp >= bestStamp)
		{
			bestStamp = stamp;
			bestName = directory + "\\" + found.cFileName;
		}
	} while (FindNextFileA(handle, &found));
	FindClose(handle);
	return bestName;
}

unsigned long long FileStamp(const std::string& path)
{
	WIN32_FILE_ATTRIBUTE_DATA info;
	if (!GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &info))
		return 0;
	return (static_cast<unsigned long long>(info.ftLastWriteTime.dwHighDateTime) << 32)
		| info.ftLastWriteTime.dwLowDateTime;
}

bool SameFileTime(const std::string& path, unsigned long long stamp)
{
	return stamp != 0 && FileStamp(path) == stamp;
}

} // namespace ESLocalSquawks
