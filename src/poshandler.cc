//-*- mode: c++; indent-tabs-mode: t; -*-
//
// Class: poshandler Copyright (c) 2018 Manuel Cano
// Author: manutalcual@gmail.com
// Date: Tue Sep 18 14:33:22 2018
// Time-stamp: <>
//
//   This program is free software; you can redistribute it and/or modify
//   it under the terms of the GNU General Public License as published by
//   the Free Software Foundation; either version 2 of the License, or
//   (at your option) any later version.
//
//   This program is distributed in the hope that it will be useful,
//   but WITHOUT ANY WARRANTY; without even the implied warranty of
//   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//   GNU General Public License for more details.
//
//   You should have received a copy of the GNU General Public License
//   along with this program; if not, write to the Free Software
//   Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA
//   02110-1301	USA
//
#include "poshandler.hh"

BOOL is_alt_tab_window(HWND hwnd)
{
    LONG_PTR exStyles = GetWindowLongPtr(hwnd, GWL_EXSTYLE);
    HWND hwndWalk = hwnd;

    if(!(exStyles & WS_EX_APPWINDOW))
    {
        hwndWalk = GetAncestor(hwnd, GA_ROOTOWNER);
    }

    HWND hwndTry = hwndWalk;
    while ((hwndTry = GetLastActivePopup(hwndWalk)) != hwndTry) {
        if (IsWindowVisible(hwndTry))
			break;
        hwndWalk = hwndTry;
    }
    // tool windows are treated as not visible, they'll appear in the
    // list
    return (hwndWalk == hwnd) && !(exStyles & WS_EX_TOOLWINDOW);
}

BOOL CALLBACK Enum (HWND hwnd, LPARAM lParam)
{
	nlogf ();
	static size_t count = 0;
	mapwin_t & windows = *(mapwin_t *)lParam;
	const int BUF_SIZE = 1024;
	char class_name[BUF_SIZE];

	::memset (class_name, 0, BUF_SIZE);

	logp (sys::e_debug, "--- Enum " << ++count << " ---");
	mcm::poshandler::get_class_name (hwnd, (LPSTR)class_name, BUF_SIZE);
	logp (sys::e_debug, "Window visible: " << IsWindowVisible(hwnd)
		  << ", zoomed " << IsZoomed(hwnd)
		  << ", iconic " << IsIconic(hwnd));
	nlogp (sys::e_debug, "Enum: Get class name: '" << class_name << "'");

    if (is_alt_tab_window(hwnd) && IsWindowVisible(hwnd)) {
		if (mcm::poshandler::discard_window_app_frame((const char *)class_name,
															   ::strlen(class_name)))
		{
			nlogp (sys::e_debug, "Discarding window (because it is an app frame).");
			nlogp (sys::e_debug, "    " << class_name);
			return TRUE;
		}

		win_t win;
        CHAR buf[260];

		win._hwnd = hwnd;
        GetWindowTextA(hwnd, buf, ARRAYSIZE(buf));
		win._title = buf;
		win._class_name = class_name;
		mcm::poshandler::get_window_placement (hwnd, win._place);
		GetWindowRect (hwnd, &win._rect);

		HMONITOR hmon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
		MONITORINFO mi;
		::memset (&mi, 0, sizeof(mi));
		mi.cbSize = sizeof(MONITORINFO);
		if (GetMonitorInfo(hmon, &mi))
			win._mon_rect = mi.rcMonitor;

		const int v_left = GetSystemMetrics(SM_XVIRTUALSCREEN);
		const int v_top = GetSystemMetrics(SM_YVIRTUALSCREEN);
		const int v_right = v_left + GetSystemMetrics(SM_CXVIRTUALSCREEN);
		const int v_bottom = v_top + GetSystemMetrics(SM_CYVIRTUALSCREEN);
		win._off_screen = (win._rect.top > v_bottom
						   || win._rect.bottom < v_top
						   || win._rect.right < v_left
						   || win._rect.left > v_right);
		logp (sys::e_debug, "Window monitor info: top "
			  << mi.rcMonitor.top << ", left "
			  << mi.rcMonitor.left << ", right "
			  << mi.rcMonitor.right << ", bottom "
			  << mi.rcMonitor.bottom << ", primary? "
			  << mi.dwFlags);
		logp (sys::e_debug, "Window class " << class_name << " position: top "
			  << win._place.rcNormalPosition.top << ", left "
			  << win._place.rcNormalPosition.left << ", right "
			  << win._place.rcNormalPosition.right << ", bottom "
			  << win._place.rcNormalPosition.bottom << ", no monitor? "
			  << (bool)(hmon == NULL) << ", calc offscreen: "
			  << win._off_screen);

		windows[win._hwnd] = win;
		//show_status (win._place.showCmd);
		//show_position (&win._place.rcNormalPosition);
	} else {
		logp (sys::e_debug, "Window is not alt-tab and/or not visible. (" << class_name << ")");
	}
    return TRUE;
}
namespace mcm {

	poshandler::rot_2::rot_2 (const std::string & str)
		: _str(str)
	{

		for (size_t i = 0; i < _str.size(); ++i) {
			if ((_str[i] + 2) > 126)
				_str[i] -= 2;
			else
				_str[i] += 2;
		}
	}

	std::string poshandler::rot_2::get_length(size_t len)
	{
		return _str.substr(0, len);
	}

	poshandler::poshandler ()
		: _clearing (false)
	{
		logf ();
		EnumWindows (&Enum, (LPARAM)&_windows);
	}

	void poshandler::get_windows ()
	{
		logf ();
		if (_clearing) {
			logp (sys::e_debug, "We are clearing, don't get more windows");
			return;
		}
		logp (sys::e_debug, "Getting current desktop windows. (clearing windows map)");
		_clearing = true;
		_windows.clear ();
		// Get windows opened
		EnumWindows (&Enum, (LPARAM)&_windows);
		_clearing = false;
		logp (sys::e_debug, "Got current desktop windows. (not clearing anymore)");
	}

	void poshandler::save_configuration (std::string file_name)
	{
		serializer serial (_windows);
		serial (file_name);
	}

	void poshandler::load_configuration (std::string file_name)
	{
		if (_clearing)
			return;
		serializer serial (_windows);
		if (!serial.deserialize(file_name)) {
			logp (sys::e_debug, "Ouch! Deserializer failed!");
		}
		for (auto & w : _windows) {
			logp (sys::e_debug, "Poshandler window: " << w.second._deserialized
				  << ", '" << w.second._title << "'.");
		}
		uniform_windows ();
	}

	static bool same_rect (const RECT & a, const RECT & b)
	{
		return a.left == b.left && a.top == b.top
			&& a.right == b.right && a.bottom == b.bottom;
	}

	// Rectangle a window should have in the normal (restored) state.
	// _rect is the real rectangle only for windows that were in the normal
	// state when saved (snapped windows differ from rcNormalPosition). For
	// minimized or maximized windows it is meaningless (a minimized
	// window's rectangle is off screen), so use the placement instead.
	static RECT saved_normal_rect (const win_t & w)
	{
		if (w._place.showCmd == SW_SHOWNORMAL)
			return w._rect;
		return w._place.rcNormalPosition;
	}

	// Puts one window back where it was saved. Returns true when the
	// window was not already in place (so a request was issued and the
	// result should be verified later), false when it already matched.
	//
	// The window's current minimized/normal state is never changed: the
	// saved layout can be older than the user's last action, and
	// un-minimizing (or minimizing) windows is not our call. A minimized
	// window only gets its restore rectangle updated.
	//
	// All requests are asynchronous and never hide, show or activate
	// the window: hiding/showing re-creates the taskbar button (which
	// scrambles the taskbar order) and changes z-order and focus.
	static bool place_window (win_t & w)
	{
		HWND hwnd = w._hwnd;
		WINDOWPLACEMENT cur;
		::memset (&cur, 0, sizeof(cur));
		cur.length = sizeof(cur);
		if (! GetWindowPlacement(hwnd, &cur))
			return false;

		const RECT target = saved_normal_rect(w);

		if (cur.showCmd == SW_SHOWMINIMIZED) {
			// Stay minimized; just fix the rectangle it will restore to.
			if (same_rect(cur.rcNormalPosition, target))
				return false;
			WINDOWPLACEMENT wp = cur;
			wp.rcNormalPosition = target;
			wp.showCmd = SW_SHOWMINNOACTIVE;
			wp.flags |= WPF_ASYNCWINDOWPLACEMENT;
			SetWindowPlacement (hwnd, &wp);
			return true;
		}

		if (w._place.showCmd == SW_SHOWMAXIMIZED) {
			MONITORINFO mi;
			::memset (&mi, 0, sizeof(mi));
			mi.cbSize = sizeof(mi);
			HMONITOR hmon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
			if (cur.showCmd == SW_SHOWMAXIMIZED
				&& GetMonitorInfo(hmon, &mi)
				&& same_rect(mi.rcMonitor, w._mon_rect))
			{
				return false;
			}
			WINDOWPLACEMENT wp = w._place;
			wp.length = sizeof(wp);
			wp.flags |= WPF_ASYNCWINDOWPLACEMENT;
			if (cur.showCmd == SW_SHOWMAXIMIZED) {
				// Maximized on the wrong monitor: restore, then maximize
				// again on the monitor that holds the saved rectangle.
				WINDOWPLACEMENT restore = wp;
				restore.showCmd = SW_SHOWNOACTIVATE;
				SetWindowPlacement (hwnd, &restore);
			}
			SetWindowPlacement (hwnd, &wp);
			return true;
		}

		// The window was normal or minimized when saved and is not
		// minimized now. A maximized window the user maximized since is
		// left alone when the saved state was minimized.
		if (cur.showCmd == SW_SHOWMAXIMIZED
			&& w._place.showCmd == SW_SHOWMINIMIZED)
		{
			return false;
		}

		// Use the real rectangle rather than rcNormalPosition so snapped
		// windows keep their snapped size.
		RECT now;
		::memset (&now, 0, sizeof(now));
		GetWindowRect (hwnd, &now);
		if (cur.showCmd == SW_SHOWNORMAL && same_rect(now, target))
			return false;

		if (cur.showCmd != SW_SHOWNORMAL) {
			WINDOWPLACEMENT wp = w._place;
			wp.length = sizeof(wp);
			wp.showCmd = SW_SHOWNOACTIVATE;
			wp.flags |= WPF_ASYNCWINDOWPLACEMENT;
			SetWindowPlacement (hwnd, &wp);
		}
		SetWindowPos (hwnd, NULL,
					  target.left, target.top,
					  target.right - target.left,
					  target.bottom - target.top,
					  SWP_NOZORDER | SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS);
		return true;
	}

	size_t poshandler::reposition ()
	{
		logf ();
		if (_clearing) {
			logp (sys::e_debug, "Clearing in progress, nothing to reposition.");
			return 0;
		}
		logp (sys::e_debug, "Repositioning.");
		size_t pending = 0;
		for (auto & item : _windows) {
			if (! IsWindow(item.second._hwnd))
				continue;
			if (place_window(item.second)) {
				logp (sys::e_debug, "Moved '" << item.second._class_name << "'.");
				++pending;
			}
		}
		return pending;
	}

	bool poshandler::window_exist (HWND & hwnd)
	{
		return _windows.find(hwnd) != _windows.end();
	}

	void poshandler::remove_window (HWND & hwnd)
	{
		logf ();
		logp (sys::e_debug, "Remove windows does nothing actually");
	}

	void poshandler::uniform_windows (poshandler & pos)
	{
		logf ();
		if (_clearing) {
			logp (sys::e_debug, "There is a clearing ongoing so no uniform windows");
			return;
		}
		_clearing = true;
		logp (sys::e_debug,
			  "We have to check if one window in current config has been "
			  "deleted in another screen configuration.");
		for (auto & item : _windows) {
			if (! pos.window_exist(item.second._hwnd)) {
				item.second._erase = true;
			}
		}

		mapwin_t::iterator b = _windows.begin();
		mapwin_t::iterator e = _windows.end();
		for ( ; b != e; ) {
			if (b->second._erase) {
				logp (sys::e_debug, "Deleting window '"
					  << b->second._class_name
					  << "', because deleted in other screen config.");
				_windows.erase (b++);
			} else {
				++b;
			}
		}
		logp (sys::e_debug, "Clearing uniformed windows done");
		_clearing = false;
	}
	void poshandler::uniform_windows ()
	{
		logf ();
		if (_clearing) {
			logp (sys::e_debug, "no uniform windows as we are clearing windows map");
			return;
		}

		logp (sys::e_debug, "Go to unform windows between several screen configurations");
		for (auto & item : _windows) {
			logp (sys::e_debug, "The window is: "
				  << item.second._hwnd << ", "
				  << item.second._deserialized << ", '"
				  << item.second._class_name << "'.");
			for (auto & other : _windows) {
				if (/* item != other and */
					!item.second._deserialized and
					other.second._deserialized and
					other.second._class_name == item.second._class_name and
					other.second._title == item.second._title)
				{
					win_t & realw = item.second; // from file
					win_t & fakew = other.second; // from OS
					logp (sys::e_debug, "\tnomalize '"
						  << realw._deserialized << "', '"
						  << realw._class_name << "', with '"
						  << fakew._deserialized << "', '"
						  << fakew._class_name << "', '"
						  << fakew._title << "'.");
					logp (sys::e_debug, "\tMin position: x "
						  << fakew._place.ptMinPosition.x
						  << ", y " << fakew._place.ptMinPosition.y);
					logp (sys::e_debug, "\tMax position: "
						  << fakew._place.ptMaxPosition.x
						  << ", y " << fakew._place.ptMaxPosition.y);
					logp (sys::e_debug, "\tPlacement: "
						  << fakew._place.ptMaxPosition.x
						  << ", top " << fakew._place.rcNormalPosition.top
						  << ", left " << fakew._place.rcNormalPosition.left
						  << ", right " << fakew._place.rcNormalPosition.right
						  << ", bottom " << fakew._place.rcNormalPosition.bottom);

					realw._place.length = sizeof(WINDOWPLACEMENT);
					realw._place.flags = fakew._place.flags;
					realw._place.showCmd = fakew._place.showCmd;
					realw._place.ptMinPosition.x = fakew._place.ptMinPosition.x;
					realw._place.ptMinPosition.y = fakew._place.ptMinPosition.y;
					realw._place.ptMaxPosition.x = fakew._place.ptMaxPosition.x;
					realw._place.ptMaxPosition.y = fakew._place.ptMaxPosition.y;
					realw._place.rcNormalPosition.top = fakew._place.rcNormalPosition.top;
					realw._place.rcNormalPosition.left = fakew._place.rcNormalPosition.left;
					realw._place.rcNormalPosition.right = fakew._place.rcNormalPosition.right;
					realw._place.rcNormalPosition.bottom = fakew._place.rcNormalPosition.bottom;
					break;
				}
			}
		}
		logp (sys::e_debug, "Uniform windows got ready to do actually the work");
		mapwin_t::iterator b = _windows.begin();
		mapwin_t::iterator e = _windows.end();

		for ( ; b != e; ) {
			if (b->second._deserialized) {
				logp (sys::e_debug, "Deleting '"
					  << b->second._class_name << "', "
					  << b->second._deserialized << ", as a deserialized window.");
				_windows.erase (b++);
			} else {
				++b;
			}
		}
		logp (sys::e_debug, "Uniform windows finished");
	}

	bool poshandler::get_window_placement (HWND hwnd, WINDOWPLACEMENT & place)
	{
		place.length = sizeof(place);
		return GetWindowPlacement(hwnd, &place);
	}

	bool poshandler::get_class_name (HWND hwnd, LPSTR buf, INT buf_size)
	{
		bool result = true;
		char window_title[200];
		UINT class_length = 0;
		UINT title_length = 0;

		::memset (window_title, 0, 200);

		class_length = GetClassNameA(hwnd, buf, buf_size);
		title_length = GetWindowTextA(hwnd, window_title, ARRAYSIZE(window_title));

		if (! class_length) {
			result = false;
		}
		std::string sum;

		sum = buf;

		logp (sys::e_debug, "Window class name: " << sum);
		if (title_length) {
			rot_2 r(window_title);
			logp (sys::e_debug, "  window title: " << window_title);
			sum += r;
			::strncpy (buf, sum.c_str(), sum.size());
		}

		return result;
	}

	bool poshandler::discard_window_app_frame (const char * class_name, INT buf_size)
	{
		const char * cn = "ApplicationFrameWindow";

		if (::strncmp((const char *)class_name, cn,
					  mcm::sys::amin(::strlen(class_name), ::strlen(cn))) == 0)
		{
			return true;
		}

		return false;
	}

} // namespace mcm
