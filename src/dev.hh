//-*- mode: c++; indent-tabs-mode: t; -*-
//
// Class: dev Copyright (c) 2018 Manuel Cano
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
#ifndef dev_hh
#define dev_hh
#include "common.hh"
#include <vector>
#include <algorithm>

BOOL CALLBACK get_enum_monitors (HMONITOR mon, HDC hdc, LPRECT rect, LPARAM data);

// Make the process per-monitor DPI aware (v2 when available). Must be
// called before any window is created. Without this Windows virtualizes
// every coordinate this process reads or writes, so saved window
// rectangles can't be restored reliably when monitors use different
// scale factors.
void enable_dpi_awareness ();

// Effective DPI of a monitor (96 when it can't be determined).
UINT get_monitor_dpi (HMONITOR mon);

class dev
{
public:
	struct monitor_t
	{
		RECT _rect;
		UINT _dpi;
		bool _primary;
	};

	dev ()
		: _monitors (0),
		  _top (0),
		  _left (0),
		  _width (0),
		  _height (0),
		  _right (0),
		  _bottom (0)
	{
		read ();
	}
	void read ()
	{
		_left = GetSystemMetrics(SM_XVIRTUALSCREEN);
		_top = GetSystemMetrics(SM_YVIRTUALSCREEN);
		_width = GetSystemMetrics(SM_CXVIRTUALSCREEN);
		_height = GetSystemMetrics(SM_CYVIRTUALSCREEN);
		_right = _left + _width;
		_bottom = _top + _height;
		_monitors = 0;
		_list.clear ();
		enum_monitors ();
		std::sort (_list.begin(), _list.end(),
				   [] (const monitor_t & a, const monitor_t & b) {
					   if (a._rect.left != b._rect.left)
						   return a._rect.left < b._rect.left;
					   return a._rect.top < b._rect.top;
				   });
		// The key identifies the whole display topology: every monitor's
		// position, size, scale and whether it is the primary one.
		_key.clear ();
		for (const monitor_t & m : _list) {
			if (! _key.empty())
				_key += ";";
			_key += mcm::sys::itoa(m._rect.left) + ",";
			_key += mcm::sys::itoa(m._rect.top) + ",";
			_key += mcm::sys::itoa(m._rect.right) + ",";
			_key += mcm::sys::itoa(m._rect.bottom) + "@";
			_key += mcm::sys::itoa((int)m._dpi);
			if (m._primary)
				_key += "*";
		}
	}
	void print ()
	{
		logp (sys::e_debug, "Metrics [print]: key: " << _key);
	}
	size_t width ()
	{
		return _width;
	}
	size_t height ()
	{
		return _height;
	}
	size_t monitors ()
	{
		return _monitors;
	}
	const std::string & key () const
	{
		return _key;
	}
	bool operator == (const dev & d) const
	{
		return _key == d._key;
	}
	bool operator != (const dev & d) const
	{
		return _key != d._key;
	}
	void enum_monitors ()
	{
		EnumDisplayMonitors(
			NULL,
			NULL,
			get_enum_monitors,
			(LPARAM) this
			);
	}
	void add_monitor (HMONITOR hmon)
	{
		MONITORINFO mi;
		ZeroMemory (&mi, sizeof(mi));
		mi.cbSize = sizeof(MONITORINFO);
		if (! GetMonitorInfo(hmon, &mi))
			return;
		monitor_t m;
		m._rect = mi.rcMonitor;
		m._dpi = get_monitor_dpi (hmon);
		m._primary = (mi.dwFlags & MONITORINFOF_PRIMARY) != 0;
		_list.push_back (m);
		++_monitors;
	}
//private:
	int _monitors;
	int _top;
	int _left;
	int _width;
	int _height;
	int _right;
	int _bottom;
	std::vector<monitor_t> _list;
	std::string _key;
};


#endif // dev_hh
