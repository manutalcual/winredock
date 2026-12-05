//
#include "dev.hh"

BOOL CALLBACK get_enum_monitors (HMONITOR mon, HDC hdc, LPRECT rect, LPARAM data)
{
	nlogf ();
	dev * d = (dev*)data;
	d->add_monitor (mon);
	return TRUE;
}

UINT get_monitor_dpi (HMONITOR mon)
{
	// GetDpiForMonitor lives in shcore.dll (Windows 8.1+), so load it
	// dynamically to keep older systems and the MinGW build working.
	typedef HRESULT (WINAPI * get_dpi_t)(HMONITOR, int, UINT *, UINT *);
	static HMODULE shcore = LoadLibraryA("shcore.dll");
	static get_dpi_t get_dpi = shcore
		? (get_dpi_t)GetProcAddress(shcore, "GetDpiForMonitor")
		: nullptr;
	UINT x = 96, y = 96;
	const int MDT_EFFECTIVE_DPI_VALUE = 0;
	if (get_dpi && SUCCEEDED(get_dpi(mon, MDT_EFFECTIVE_DPI_VALUE, &x, &y)))
		return x;
	return 96;
}

void enable_dpi_awareness ()
{
	// Newest first; each call fails harmlessly when unsupported or when
	// awareness was already set (e.g. by a manifest).
	typedef BOOL (WINAPI * set_context_t)(HANDLE);
	typedef HRESULT (WINAPI * set_awareness_t)(int);
	typedef BOOL (WINAPI * set_aware_t)(void);

	HMODULE user32 = GetModuleHandleA("user32.dll");
	if (user32) {
		set_context_t set_context =
			(set_context_t)GetProcAddress(user32, "SetProcessDpiAwarenessContext");
		if (set_context) {
			// DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 = -4,
			// DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE = -3
			if (set_context((HANDLE)(INT_PTR)-4))
				return;
			if (set_context((HANDLE)(INT_PTR)-3))
				return;
		}
	}
	HMODULE shcore = LoadLibraryA("shcore.dll");
	if (shcore) {
		set_awareness_t set_awareness =
			(set_awareness_t)GetProcAddress(shcore, "SetProcessDpiAwareness");
		// PROCESS_PER_MONITOR_DPI_AWARE = 2
		if (set_awareness && SUCCEEDED(set_awareness(2)))
			return;
	}
	if (user32) {
		set_aware_t set_aware = (set_aware_t)GetProcAddress(user32, "SetProcessDPIAware");
		if (set_aware)
			set_aware();
	}
}
