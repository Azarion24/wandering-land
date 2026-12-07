#include "sky.h"

#include <math.h>
#include "util.h"

static int day_of_week(int y, int m, int d)
{
    static int t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    if (m < 3) y -= 1;
    return (y + y/4 - y/100 + y/400 + t[m-1] + d) % 7; // 0=Sunday
}

static int last_sunday(int y, int m)
{
    int d = 31;
    while (day_of_week(y, m, d) != 0) d--;
    return d;
}

static int is_eu_dst_utc(struct tm *utc)
{
    int y = utc->tm_year + 1900;
    int m = utc->tm_mon + 1;
    int d = utc->tm_mday;
    int h = utc->tm_hour;

    int startDay = last_sunday(y, 3);
    int endDay = last_sunday(y, 10);

    if (m < 3 || m > 10) return 0;
    if (m > 3 && m < 10) return 1;
    if (m == 3)
    {
        if (d > startDay) return 1;
        if (d < startDay) return 0;
        return h >= 1;
    }
    if (m == 10)
    {
        if (d < endDay) return 1;
        if (d > endDay) return 0;
        return h < 1;
    }
    return 0;
}

int wroclaw_offset_minutes(time_t utcTime)
{
    struct tm *utc = gmtime(&utcTime);
    if (!utc) return 60;
    int dst = is_eu_dst_utc(utc);
    return 60 + (dst ? 60 : 0);
}

void sun_position(float lat_deg, float lon_deg, int dayOfYear, float localMinutes, float tzOffsetMinutes,
                         float *outElevDeg, float *outAzDeg)
{
    float lat = deg2rad(lat_deg);
    float gamma = 2.0f * (float)PI / 365.0f * (dayOfYear - 1 + (localMinutes / 1440.0f) - 0.5f);
    float eqtime = 229.18f * (0.000075f + 0.001868f * cosf(gamma) - 0.032077f * sinf(gamma)
                              - 0.014615f * cosf(2*gamma) - 0.040849f * sinf(2*gamma));
    float decl = 0.006918f - 0.399912f * cosf(gamma) + 0.070257f * sinf(gamma)
                 - 0.006758f * cosf(2*gamma) + 0.000907f * sinf(2*gamma)
                 - 0.002697f * cosf(3*gamma) + 0.00148f * sinf(3*gamma);

    float timeOffset = eqtime + 4.0f * lon_deg - tzOffsetMinutes;
    float tst = localMinutes + timeOffset;
    while (tst < 0) tst += 1440.0f;
    while (tst >= 1440.0f) tst -= 1440.0f;

    float ha = deg2rad(tst / 4.0f - 180.0f);
    float cosZen = sinf(lat) * sinf(decl) + cosf(lat) * cosf(decl) * cosf(ha);
    cosZen = fclamp(cosZen, -1.0f, 1.0f);
    float zen = acosf(cosZen);
    float elev = (float)PI/2.0f - zen;

    float az = atan2f(sinf(ha), cosf(ha) * sinf(lat) - tanf(decl) * cosf(lat));
    az = az + (float)PI;

    if (outElevDeg) *outElevDeg = rad2deg(elev);
    if (outAzDeg) *outAzDeg = rad2deg(az);
}

static double julian_day(int y, int m, int d, double hour)
{
    if (m <= 2) { y -= 1; m += 12; }
    int A = y / 100;
    int B = 2 - A + (A / 4);
    return (int)(365.25 * (y + 4716)) + (int)(30.6001 * (m + 1)) + d + B - 1524.5 + hour / 24.0;
}

float moon_phase_fraction(time_t utcTime)
{
    struct tm *utc = gmtime(&utcTime);
    if (!utc) return 0.0f;
    int y = utc->tm_year + 1900;
    int m = utc->tm_mon + 1;
    int d = utc->tm_mday;
    double hour = utc->tm_hour + utc->tm_min / 60.0 + utc->tm_sec / 3600.0;
    double jd = julian_day(y, m, d, hour);
    double daysSince = jd - 2451550.1; // 2000-01-06 18:14 UTC
    double synodic = 29.530588853;
    double phase = fmod(daysSince, synodic);
    if (phase < 0) phase += synodic;
    return (float)(phase / synodic);
}
