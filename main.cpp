#include <Windows.h>
#include <atomic>
#include <fstream>
#include <mutex>
#include <string>

#include "tier0/icvar.h"
#include "launch_options.h"

ICvar* g_pCVar = nullptr;

static constexpr char PluginVersion[] = "0.6.0-dev.2";
static constexpr char SupportedServerVersion[] = "2000950";
static constexpr char SupportedEngineChangelist[] = "11268870";
using ConnectFn = bool (*)(IAppSystem*, CreateInterfaceFn);
static std::atomic<ConnectFn> originalConnect = nullptr;
static std::atomic<bool> hookReady = false;

static bool Connect(IAppSystem* appSystem, CreateInterfaceFn factory)
{
	if (!originalConnect.load()(appSystem, factory))
	{
		Warning("[cvar-unhide-s2] The original server Connect failed.\n");
		return false;
	}

	static std::mutex registrationMutex;
	const std::lock_guard lock(registrationMutex);
	if (!hookReady || g_pCVar)
		return true;

	g_pCVar = factory ? static_cast<ICvar*>(factory(CVAR_INTERFACE_VERSION, nullptr)) : nullptr;
	if (!g_pCVar)
	{
		Warning("[cvar-unhide-s2] %s is unavailable. Commands skipped.\n", CVAR_INTERFACE_VERSION);
		return true;
	}

	ConVar_Register(FCVAR_RELEASE);
	Msg("[cvar-unhide-s2] %s connected. Commands registered.\n", CVAR_INTERFACE_VERSION);
	return true;
}

static HMODULE serverModule = nullptr;
static bool supportedBuild = false;

static CreateInterfaceFn LoadServerFactory()
{
	if (!HasInsecureSwitch(GetCommandLineW()))
	{
		Warning("[cvar-unhide-s2] Add -insecure to the CS2 launch options.\n");
		return nullptr;
	}

	const char* gameDirectory = Plat_GetGameDirectory();
	if (!gameDirectory || !*gameDirectory)
	{
		Warning("[cvar-unhide-s2] The engine did not provide a game directory.\n");
		return nullptr;
	}

	const std::string csgo = std::string(gameDirectory) + "\\csgo";
	const std::string serverPath = csgo + "\\bin\\win64\\server.dll";
	serverModule = LoadLibraryExA(serverPath.c_str(), nullptr,
		LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
	if (!serverModule)
	{
		Warning("[cvar-unhide-s2] Could not load the original server.dll (Win32 error %lu): %s\n",
			GetLastError(), serverPath.c_str());
		return nullptr;
	}

	const auto factory = reinterpret_cast<CreateInterfaceFn>(GetProcAddress(serverModule, "CreateInterface"));
	if (!factory)
	{
		Warning("[cvar-unhide-s2] Original server.dll has no CreateInterface (Win32 error %lu).\n", GetLastError());
		FreeLibrary(serverModule);
		serverModule = nullptr;
		return nullptr;
	}

	std::ifstream versionFile(csgo + "\\steam.inf");
	std::string serverVersion = "unknown";
	for (std::string line; std::getline(versionFile, line);)
	{
		if (line.starts_with("ServerVersion="))
		{
			serverVersion = line.substr(sizeof("ServerVersion=") - 1);
			break;
		}
	}
	std::ifstream changelistFile(std::string(gameDirectory) + "\\bin\\built_from_cl.txt");
	std::string changelist;
	changelistFile >> changelist;
	supportedBuild = serverVersion == SupportedServerVersion && changelist == SupportedEngineChangelist;
	Msg("[cvar-unhide-s2] %s, server version %s, engine changelist %s.\n",
		PluginVersion, serverVersion.c_str(), changelist.empty() ? "unknown" : changelist.c_str());
	if (!supportedBuild)
		Warning("[cvar-unhide-s2] Build not reviewed for this SDK. Forwarding without plugin commands.\n");
	return factory;
}

static void HookServerConnect(void* config)
{
	static std::mutex hookMutex;
	const std::lock_guard lock(hookMutex);
	if (originalConnect)
		return;

	// The pinned Win64 IAppSystem ABI places Connect in vtable slot zero.
	auto slot = *static_cast<ConnectFn**>(config);
	HMODULE owner = nullptr;
	if (!slot || !*slot || !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
		GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(*slot), &owner) || owner != serverModule)
	{
		Warning("[cvar-unhide-s2] Unexpected %s Connect target. Commands skipped.\n", SOURCE2SERVERCONFIG_INTERFACE_VERSION);
		return;
	}

	DWORD oldProtect = 0;
	if (!VirtualProtect(slot, sizeof(*slot), PAGE_READWRITE, &oldProtect))
	{
		Warning("[cvar-unhide-s2] Could not prepare the Connect hook (Win32 error %lu).\n", GetLastError());
		return;
	}

	const auto target = *slot;
	originalConnect = target;
	auto writableSlot = reinterpret_cast<void* volatile*>(slot);
	InterlockedExchangePointer(writableSlot, reinterpret_cast<void*>(&Connect));
	DWORD ignored = 0;
	if (!VirtualProtect(slot, sizeof(*slot), oldProtect, &ignored))
	{
		const DWORD error = GetLastError();
		InterlockedExchangePointer(writableSlot, reinterpret_cast<void*>(target));
		const BOOL restored = VirtualProtect(slot, sizeof(*slot), oldProtect, &ignored);
		Warning("[cvar-unhide-s2] Connect hook reverted (Win32 error %lu, protection restored: %s).\n",
			error, restored ? "yes" : "no");
		return;
	}
	hookReady = true;
}

DLL_EXPORT void* CreateInterface(const char* name, int* returnCode)
{
	if (returnCode)
		*returnCode = IFACE_FAILED;
	if (!name)
		return nullptr;

	static const auto factory = LoadServerFactory();
	if (!factory)
		return nullptr;

	void* original = factory(name, returnCode);
	if (supportedBuild && std::strcmp(name, SOURCE2SERVERCONFIG_INTERFACE_VERSION) == 0)
	{
		if (original)
			HookServerConnect(original);
		else
			Warning("[cvar-unhide-s2] Original server.dll did not return %s.\n", name);
	}
	return original;
}
