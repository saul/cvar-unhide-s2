#include <Windows.h>
#include <fstream>
#include <map>
#include <sstream>
#include <string>

#include "tier0/icvar.h"

static constexpr uint64 HiddenFlags = FCVAR_HIDDEN | FCVAR_DEVELOPMENTONLY | FCVAR_DEFENSIVE;

CON_COMMAND(cvar_unhide, "Reveal hidden and development-only commands and variables in this session.")
{
	int commandCount = 0;
	int variableCount = 0;

	for (auto handle = g_pCVar->FindFirstConCommand(); handle.IsValidRef(); handle = g_pCVar->FindNextConCommand(handle))
	{
		auto command = g_pCVar->GetConCommandData(handle);
		if (command && command->GetName() && *command->GetName() && (command->GetFlags() & HiddenFlags))
		{
			Msg("- %s\n", command->GetName());
			command->RemoveFlags(HiddenFlags);
			++commandCount;
		}
	}
	for (auto handle = g_pCVar->FindFirstConVar(); handle.IsValidRef(); handle = g_pCVar->FindNextConVar(handle))
	{
		auto variable = g_pCVar->GetConVarData(handle);
		if (variable && variable->GetName() && *variable->GetName() && !variable->IsFlagSet(FCVAR_REFERENCE) &&
			variable->IsFlagSet(HiddenFlags))
		{
			Msg("- %s\n", variable->GetName());
			variable->RemoveFlags(HiddenFlags);
			++variableCount;
		}
	}
	Msg("[cvar-unhide-s2] Removed hidden flags from %d commands and %d variables.\n", commandCount, variableCount);
}

static std::string FormatFlags(uint64 mask)
{
	struct FlagLabel { uint64 flag; const char* label; };
	static constexpr FlagLabel labels[] = {
		{FCVAR_DEVELOPMENTONLY, "devonly"}, {FCVAR_GAMEDLL, "sv"}, {FCVAR_CLIENTDLL, "cl"},
		{FCVAR_HIDDEN, "hidden"}, {FCVAR_PROTECTED, "prot"}, {FCVAR_SPONLY, "sp"},
		{FCVAR_ARCHIVE, "a"}, {FCVAR_NOTIFY, "nf"}, {FCVAR_USERINFO, "user"},
		{FCVAR_UNLOGGED, "unlogged"}, {FCVAR_REPLICATED, "rep"}, {FCVAR_CHEAT, "cheat"},
		{FCVAR_PER_USER, "per_user"}, {FCVAR_DEMO, "demo"}, {FCVAR_DONTRECORD, "norecord"},
		{FCVAR_RELEASE, "release"}, {FCVAR_NOT_CONNECTED, "notconnected"},
		{FCVAR_SERVER_CAN_EXECUTE, "server_can_execute"}, {FCVAR_SERVER_CANNOT_QUERY, "server_cannot_query"},
		{FCVAR_CLIENTCMD_CAN_EXECUTE, "clientcmd_can_execute"}, {FCVAR_EXECUTE_PER_TICK, "per_tick"},
		{FCVAR_DEFENSIVE, "defensive"},
	};
	std::ostringstream text;
	for (const auto& [flag, label] : labels)
	{
		if (mask & flag)
			text << label << ", ";
	}
	text << "0x" << std::hex << mask;
	return text.str();
}

static std::string MarkdownEscape(const char* value)
{
	std::string text = value ? value : "";
	struct Escape { const char* from; const char* to; };
	static constexpr Escape escapes[] = {
		{"\\", "\\\\"}, {"&", "&amp;"}, {"<", "&lt;"}, {">", "&gt;"}, {"[", "\\["},
		{"]", "\\]"}, {"\r\n", "\n"}, {"\r", "\n"}, {"\n", "<br>"}, {"|", "\\|"},
	};
	for (const auto& [from, to] : escapes)
	{
		for (size_t pos = text.find(from); pos != std::string::npos; pos = text.find(from, pos + std::strlen(to)))
			text.replace(pos, std::strlen(from), to);
	}
	return text;
}

static std::string FormatValue(const CVarTypeTraits& type, const CVValue_t* value)
{
	if (!value || value == CVValue_t::InvalidValue())
		return {};
	CBufferStringN<128> text;
	type.ValueToString(value, text);
	return MarkdownEscape(text.Get());
}

CON_COMMAND(cvarlist_md, "Write console variables and commands to Markdown. Pass hidden to include hidden entries.")
{
	const bool showHidden = args.ArgC() > 1 && _stricmp(args.Arg(1), "hidden") == 0;
	std::multimap<std::string, std::string> rows;

	for (auto handle = g_pCVar->FindFirstConCommand(); handle.IsValidRef(); handle = g_pCVar->FindNextConCommand(handle))
	{
		const auto command = g_pCVar->GetConCommandData(handle);
		if (!command || !command->GetName() || !*command->GetName() ||
			(!showHidden && (command->GetFlags() & HiddenFlags)))
			continue;
		rows.emplace(command->GetName(), "ConCommand | | " + FormatFlags(command->GetFlags()) +
			" | | | | | " + MarkdownEscape(command->GetHelpText()));
	}
	for (auto handle = g_pCVar->FindFirstConVar(); handle.IsValidRef(); handle = g_pCVar->FindNextConVar(handle))
	{
		const auto variable = g_pCVar->GetConVarData(handle);
		if (!variable || !variable->GetName() || !*variable->GetName() || variable->IsFlagSet(FCVAR_REFERENCE) ||
			(!showHidden && variable->IsFlagSet(HiddenFlags)))
			continue;

		std::string typeName = "unknown";
		std::string values = " | | | ";
		if (variable->GetType() >= 0 && variable->GetType() < EConVarType_MAX)
		{
			const auto& type = *variable->TypeTraits();
			typeName = type.m_TypeName;
			if (variable->IsFlagSet(FCVAR_PROTECTED))
				values = "(redacted) | (redacted) | | ";
			else
				values = FormatValue(type, variable->DefaultValue()) + " | " +
					FormatValue(type, variable->Value(CSplitScreenSlot(0))) + " | " +
					FormatValue(type, variable->MinValue()) + " | " + FormatValue(type, variable->MaxValue());
		}
		rows.emplace(variable->GetName(), "ConVar | " + typeName + " | " + FormatFlags(variable->GetFlags()) +
			" | " + values + " | " + MarkdownEscape(variable->GetHelpText()));
	}

	const char* directory = Plat_GetGameDirectory();
	if (!directory || !*directory)
	{
		Warning("[cvar-unhide-s2] The engine did not provide an export directory.\n");
		return;
	}
	const std::string output = std::string(directory) + "\\csgo\\cvarlist.md";
	const std::string temporary = output + ".tmp";
	std::ofstream file(temporary);
	if (!file)
	{
		Warning("[cvar-unhide-s2] Could not open %s for writing.\n", temporary.c_str());
		return;
	}

	file << "Name | Kind | Type | Flags | Default | Current (slot 0) | Min | Max | Description\n";
	file << "---- | ---- | ---- | ----- | ------- | ---------------- | --- | --- | -----------\n";
	for (const auto& [name, row] : rows)
		file << MarkdownEscape(name.c_str()) << " | " << row << '\n';
	file.close();
	if (!file || !MoveFileExA(temporary.c_str(), output.c_str(), MOVEFILE_REPLACE_EXISTING))
	{
		DeleteFileA(temporary.c_str());
		Warning("[cvar-unhide-s2] Could not complete export to %s.\n", output.c_str());
		return;
	}
	Msg("[cvar-unhide-s2] Wrote %zu entries to %s.\n", rows.size(), output.c_str());
}
