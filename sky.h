#pragma once

#include <time.h>

// UTC offset of Wrocław in minutes, with EU daylight saving time
int wroclaw_offset_minutes(time_t utcTime);
// solar elevation and azimuth (NOAA approximation) for a place and local time
void sun_position(float lat_deg, float lon_deg, int dayOfYear, float localMinutes, float tzOffsetMinutes,
                  float *outElevDeg, float *outAzDeg);
// moon phase in [0, 1): 0 = new moon, 0.5 = full moon
float moon_phase_fraction(time_t utcTime);
