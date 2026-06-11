/*
 * pd_helios
 * © 2019-2026 Tim Redfern
 * licenced under the LGPL v3.0
 * see LICENSE
 */

#include "pd_helios.h"

#define _USE_MATH_DEFINES

#include <cmath>

#define RAD_2_DEG (180.0f / (float)M_PI)

using namespace std;

template<typename T>
static T clamp_val(T v, T lo, T hi) {
	return v < lo ? lo : (v > hi ? hi : v);
}

// Convert normalised point (-1..1) to DAC coordinates (0..65535)
static HeliosPointHighRes toDAC(float x, float y, uint8_t r, uint8_t g, uint8_t b,
								const point& centre, int intensity) {
	HeliosPointHighRes hp;
	hp.x = (uint16_t)clamp_val(int((x + centre.x + 1.0f) * 32767.5f), 0, 0xFFFF);
	hp.y = (uint16_t)clamp_val(int((y + centre.y + 1.0f) * 32767.5f), 0, 0xFFFF);
	hp.r = (uint16_t)clamp_val(int(r * intensity / 255.0f * 257.0f), 0, 0xFFFF);
	hp.g = (uint16_t)clamp_val(int(g * intensity / 255.0f * 257.0f), 0, 0xFFFF);
	hp.b = (uint16_t)clamp_val(int(b * intensity / 255.0f * 257.0f), 0, 0xFFFF);
	return hp;
}

// Blank version (colour = 0)
static HeliosPointHighRes toDACBlank(float x, float y, const point& centre) {
	HeliosPointHighRes hp;
	hp.x = (uint16_t)clamp_val(int((x + centre.x + 1.0f) * 32767.5f), 0, 0xFFFF);
	hp.y = (uint16_t)clamp_val(int((y + centre.y + 1.0f) * 32767.5f), 0, 0xFFFF);
	hp.r = hp.g = hp.b = 0;
	return hp;
}

static float getLineDegreesAtIndex(vector<point>& line, int i) {
	if (i < 1 || i > (int)(line.size() - 2)) {
		return 0.0f;
	}
	float dot = ((line[i].x - line[i-1].x) * (line[i+1].x - line[i].x)) +
				((line[i].y - line[i-1].y) * (line[i+1].y - line[i].y));
	float det = ((line[i].x - line[i-1].x) * (line[i+1].y - line[i].y)) -
				((line[i].y - line[i-1].y) * (line[i+1].x - line[i].x));
	return atan2(det, dot) * RAD_2_DEG;
}

int Helios::draw(std::vector<point>& points) {
	line = points;
	return draw();
}

int Helios::draw() {
	if (line.empty()) return -2;

	// Subdivide spacing in normalised coords
	// User-facing subdivide is in legacy 12-bit units; convert to -1..1 range
	float subdiv_norm = subdivide / 2048.0f;

	vector<HeliosPointHighRes> points;

	// Blank points to position laser at start
	for (int l = 0; l < blank_num; l++) {
		points.push_back(toDACBlank(line[0].x, line[0].y, output_centre));
	}

	// Step through line points
	for (int i = 0; i < (int)line.size(); i++) {

		float angle = std::abs(getLineDegreesAtIndex(line, i));

		// Dwell points at corners for galvo settling
		int num_dwellpoints = 0;

		if (i == (int)line.size() - 1) {
			num_dwellpoints = blank_num / 2;
		}

		if (angle > max_angle) {
			num_dwellpoints = (int)((angle / 180.0f) * blank_num);
		}

		for (int l = 0; l < num_dwellpoints; l++) {
			points.push_back(toDAC(line[i].x, line[i].y,
								   line[i].r, line[i].g, line[i].b,
								   output_centre, intensity));
		}

		// Interpolate waypoints between this point and the next
		if (i + 1 < (int)line.size()) {
			float dist = line[i].distance(line[i + 1]);
			for (float j = 0; j < dist; j += subdiv_norm) {
				float amt = j / dist;
				float ix = line[i].x * (1.0f - amt) + line[i+1].x * amt;
				float iy = line[i].y * (1.0f - amt) + line[i+1].y * amt;
				uint8_t ir = (uint8_t)(line[i].r * (1.0f - amt) + line[i+1].r * amt);
				uint8_t ig = (uint8_t)(line[i].g * (1.0f - amt) + line[i+1].g * amt);
				uint8_t ib = (uint8_t)(line[i].b * (1.0f - amt) + line[i+1].b * amt);
				points.push_back(toDAC(ix, iy, ir, ig, ib, output_centre, intensity));
			}
		}
	}

	if (device != HELIOS_NODEVICE && enabled) {
		// Poll GetStatus with timeout (avoid blocking indefinitely)
		int timeout = 100;
		while (!dac.GetStatus(device) && --timeout > 0) {
			std::this_thread::sleep_for(std::chrono::milliseconds(1));
		}
		if (timeout <= 0) return -3;

		int numPoints = std::min(HELIOS_MAX_POINTS, (int)points.size());
		int ret = dac.WriteFrameHighResolution(device, pps, HELIOS_FLAGS_DEFAULT,
											   points.data(), numPoints);
		if (ret == HELIOS_SUCCESS) {
			return (int)points.size();
		}
		return ret;
	}

	return -2;
}
