#pragma once

#include <Windows.h>
#include <shellapi.h>
#include <cwchar>

inline bool HasInsecureSwitch(const wchar_t* commandLine)
{
	int count = 0;
	auto args = CommandLineToArgvW(commandLine, &count);
	if (!args)
		return false;

	bool insecure = false;
	for (int i = 1; i < count && !insecure; ++i)
		insecure = _wcsicmp(args[i], L"-insecure") == 0;
	LocalFree(args);
	return insecure;
}
