/*
 * pd_helios
 * © 2019-2026 Tim Redfern
 * licenced under the LGPL v3.0
 * see LICENSE
 */

#ifndef Helios_h
#define Helios_h
#define HELIOS_VERSION 0.3
#define HELIOS_NODEVICE -1

#define DEFAULT_SUBDIVIDE 15
#define DEFAULT_BLANK_NUM 8
#define DEFAULT_MAX_ANGLE 15.0f

#include "sdk/HeliosDac.h"

#include <iostream>
#include <cmath>
#include <thread>
#include <chrono>

// Point class with float coordinates (-1.0 to 1.0) and 8-bit colour
class point {
public:
	point() : x(0), y(0), r(0), g(0), b(0) {}
	point(float _x, float _y) : x(_x), y(_y), r(0), g(0), b(0) {}
	point(float _x, float _y, uint8_t _r, uint8_t _g, uint8_t _b)
		: x(_x), y(_y), r(_r), g(_g), b(_b) {}

	point operator+(const point& p) const {
		return point(x + p.x, y + p.y);
	}
	point& operator+=(const point& p) {
		x += p.x;
		y += p.y;
		return *this;
	}
	bool operator!=(const point& p) const {
		return !(x == p.x && y == p.y);
	}
	float distance(const point& p) const {
		return std::sqrt((p.x - x) * (p.x - x) + (p.y - y) * (p.y - y));
	}

	float x, y;
	uint8_t r, g, b;
};

class Helios
{
public:

	Helios(int _pps = 20000, int _intensity = 255, int _device = 0,
		   int _subdivide = DEFAULT_SUBDIVIDE, int _blank_num = DEFAULT_BLANK_NUM,
		   float _max_angle = DEFAULT_MAX_ANGLE, bool _enabled = false)
	{
		std::cout << "pd_helios v" << HELIOS_VERSION
				  << " (SDK v" << HELIOS_SDK_VERSION << ")";

		int numdevices = dac.OpenDevices();
		for (int i = 0; i < numdevices; i++) {
			char name[32];
			dac.GetName(i, name);
			std::cout << ": found DAC " << i << " [" << name
					  << "] firmware v" << dac.GetFirmwareVersion(i) << std::endl;
		}
		if (!numdevices) {
			std::cout << ": no devices found" << std::endl;
			device = HELIOS_NODEVICE;
		}
		else if (_device >= numdevices) {
			std::cout << ": could not open device " << _device << std::endl;
			device = HELIOS_NODEVICE;
		}
		else {
			device = _device;
			pps = _pps;
			dac.SetShutter(device, false);
		}
		intensity = _intensity;
		subdivide = _subdivide;
		blank_num = _blank_num;
		max_angle = _max_angle;
		enabled = _enabled;
		output_centre = point(0, 0);
	}

	~Helios()
	{
		dac.CloseDevices();
	}

	int rescan() {
		int numdevices = dac.ReScanDevices();
		for (int i = 0; i < numdevices; i++) {
			char name[32];
			dac.GetName(i, name);
			std::cout << "pd_helios: DAC " << i << " [" << name << "]"
					  << (dac.GetIsClosed(i) ? " (closed)" : "") << std::endl;
		}
		if (device == HELIOS_NODEVICE && numdevices > 0) {
			device = 0;
			dac.SetShutter(device, false);
			std::cout << "pd_helios: connected to device 0" << std::endl;
		}
		return numdevices;
	}

	void set_centre(point c) {
		if (c != output_centre) {
			output_centre = c;
		}
	}
	void set_pts(int n) {
		if (n != pps) {
			pps = n;
		}
	}
	void set_intensity(int i) {
		if (i >= 0 && i <= 255 && i != intensity) {
			intensity = i;
		}
	}
	void set_subdivide(int i) {
		if (i > 0 && i < 256 && i != subdivide) {
			subdivide = i;
		}
	}
	void set_blanknum(int i) {
		if (i >= 0 && i < 256 && i != blank_num) {
			blank_num = i;
		}
	}
	void set_maxangle(float f) {
		if (f >= 0.0f && f < 90.0f && f != max_angle) {
			max_angle = f;
		}
	}
	void set_enabled(bool e) {
		if (e != enabled) {
			enabled = e;
			if (!enabled) {
				if (device != HELIOS_NODEVICE) {
					dac.Stop(device);
				}
			}
		}
	}
	int get_pts() {
		return pps;
	}

	// Draw a new set of points (normalised float coords)
	int draw(std::vector<point>& points);

	// Repeat previous drawing (intensity is re-calculated)
	int draw();

private:

	int device = HELIOS_NODEVICE;
	HeliosDac dac;
	int pps = 20000;
	int intensity = 255;

	bool enabled = false;

	int subdivide = DEFAULT_SUBDIVIDE;
	int blank_num = DEFAULT_BLANK_NUM;
	float max_angle = DEFAULT_MAX_ANGLE;

	point output_centre;

	std::vector<point> line;
};

#endif //Helios_h
