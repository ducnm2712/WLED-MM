#pragma once
#include "wled.h"

class LunarCalendarUsermod : public Usermod {
  private:
    unsigned long lastUpdate = 0;
    int lunarDay = 1, lunarMonth = 1, lunarYear = 2026;
    bool isLeapMonth = false;
    String lunarStr = "";
    String lastAppliedStr = "";

    // Cấu hình trên Web UI (Config -> Usermods)
    bool enabled = true;
    uint8_t targetSegment = 1; // Segment dành cho Âm lịch (0 = hàng 1, 1 = hàng 2, 2 = hàng 3)

    int jdFromDate(int dd, int mm, int yy) {
      int a = (14 - mm) / 12;
      int y = yy + 4800 - a;
      int m = mm + 12 * a - 3;
      return dd + (153 * m + 2) / 5 + 365 * y + y / 4 - y / 100 + y / 400 - 32045;
    }

    int getNewMoonDay(int k, float timeZone) {
      double T = k / 1236.85;
      double T2 = T * T, T3 = T2 * T, dr = PI / 180.0;
      double Jd1 = 2415020.75933 + 29.53058868 * k + 0.0001178 * T2 - 0.000000155 * T3;
      Jd1 += 0.00033 * sin((166.56 + 132.87 * T - 0.009173 * T2) * dr);
      double M = 359.2242 + 29.10535608 * k - 0.0000333 * T2 - 0.00000347 * T3;
      double Mpr = 306.0253 + 385.81691806 * k + 0.0107306 * T2 + 0.00001236 * T3;
      double F = 21.2964 + 390.67050646 * k - 0.0016528 * T2 - 0.00000239 * T3;
      double C1 = (0.1734 - 0.000393 * T) * sin(M * dr) + 0.0021 * sin(2 * dr * M);
      C1 -= 0.4068 * sin(Mpr * dr) + 0.0161 * sin(dr * 2 * Mpr) - 0.0004 * sin(dr * 3 * Mpr);
      C1 += 0.0104 * sin(dr * 2 * F) - 0.0051 * sin(dr * (M + Mpr)) - 0.0074 * sin(dr * (M - Mpr));
      C1 += 0.0004 * sin(dr * (2 * F + M)) - 0.0004 * sin(dr * (2 * F - M)) - 0.0006 * sin(dr * (2 * F + Mpr));
      C1 += 0.0010 * sin(dr * (2 * F - Mpr)) + 0.0005 * sin(dr * (2 * Mpr + M));
      double deltat = (T < -11) ? (0.001 + 0.000839 * T + 0.0002261 * T2 - 0.00000845 * T3 - 0.000000081 * T * T3)
                                : (-0.000278 + 0.000265 * T + 0.000262 * T2);
      return int(floor(Jd1 + C1 - deltat + 0.5 + timeZone / 24.0));
    }

    int getSunLongitude(int jdn, float timeZone) {
      double T = (jdn - 2451545.5 - timeZone / 24.0) / 36525.0;
      double T2 = T * T, dr = PI / 180.0;
      double M = 357.52910 + 35999.05030 * T - 0.0001559 * T2 - 0.00000048 * T * T2;
      double L0 = 280.46645 + 36000.76983 * T + 0.0003032 * T2;
      double DL = (1.914600 - 0.004817 * T - 0.000014 * T2) * sin(dr * M);
      DL += (0.019993 - 0.000101 * T) * sin(dr * 2 * M) + 0.000290 * sin(dr * 3 * M);
      double L = (L0 + DL) * dr;
      L = L - PI * 2 * (floor(L / (PI * 2)));
      return int(floor(L / PI * 6));
    }

    int getLunarMonth11(int yy, float timeZone) {
      int off = jdFromDate(31, 12, yy) - 2415021;
      int k = int(floor(off / 29.530588853));
      int nm = getNewMoonDay(k, timeZone);
      if (getSunLongitude(nm, timeZone) >= 9) nm = getNewMoonDay(k - 1, timeZone);
      return nm;
    }

    int getLeapMonthOffset(int a11, float timeZone) {
      int k = int(floor((a11 - 2415021.076998695) / 29.530588853 + 0.5));
      int last = 0, i = 1;
      int arc = getSunLongitude(getNewMoonDay(k + i, timeZone), timeZone);
      do {
        last = arc;
        i++;
        arc = getSunLongitude(getNewMoonDay(k + i, timeZone), timeZone);
      } while (arc != last && i < 14);
      return i - 1;
    }

    void convertSolar2Lunar(int dd, int mm, int yy, float timeZone) {
      int dayNumber = jdFromDate(dd, mm, yy);
      int k = int(floor((dayNumber - 2415021.076998695) / 29.530588853));
      int monthStart = getNewMoonDay(k + 1, timeZone);
      if (monthStart > dayNumber) monthStart = getNewMoonDay(k, timeZone);
      int a11 = getLunarMonth11(yy, timeZone);
      int b11 = a11;
      if (a11 >= monthStart) {
        lunarYear = yy;
        a11 = getLunarMonth11(yy - 1, timeZone);
      } else {
        lunarYear = yy + 1;
        b11 = getLunarMonth11(yy + 1, timeZone);
      }
      lunarDay = dayNumber - monthStart + 1;
      int diff = int(floor((monthStart - a11) / 29.0));
      isLeapMonth = false;
      lunarMonth = diff + 11;
      if (b11 - a11 > 365) {
        int leapMonthDiff = getLeapMonthOffset(a11, timeZone);
        if (diff >= leapMonthDiff) {
          lunarMonth = diff + 10;
          if (diff == leapMonthDiff) isLeapMonth = true;
        }
      }
      if (lunarMonth > 12) lunarMonth -= 12;
      if (lunarMonth >= 11 && diff < 4) lunarYear -= 1;

      char buf[32];
      snprintf(buf, sizeof(buf), "Am lich: %02d/%02d%s", lunarDay, lunarMonth, isLeapMonth ? "N" : "");
      lunarStr = String(buf);
    }

    void updateSegmentName(uint8_t segId, const String& text) {
      if (segId >= strip.getSegmentsNum()) return;
      Segment& seg = strip.getSegment(segId);
      if (seg.name != nullptr && text.equals(seg.name)) return;
      
      if (seg.name != nullptr) {
        delete[] seg.name;
        seg.name = nullptr;
      }
      size_t len = text.length();
      if (len > 0) {
        seg.name = new char[len + 1];
        if (seg.name != nullptr) {
          strcpy(seg.name, text.c_str());
        }
      }
    }

  public:
    void setup() override {}

    void loop() override {
      if (!enabled) return;
      if (millis() - lastUpdate < 5000) return;
      lastUpdate = millis();

      if (toki.isTick()) return;
      time_t now = toki.second();
      if (year(now) < 2025) return; // Chờ đồng bộ giờ NTP xong mới cập nhật

      convertSolar2Lunar(day(now), month(now), year(now), 7.0);
      updateSegmentName(targetSegment, lunarStr);
    }

    void addToConfig(JsonObject& root) override {
      JsonObject top = root.createNestedObject("LunarCalendar");
      top["enabled"] = enabled;
      top["targetSegment"] = targetSegment;
    }

    bool readFromConfig(JsonObject& root) override {
      JsonObject top = root["LunarCalendar"];
      if (top.isNull()) return false;
      enabled = top["enabled"] | enabled;
      targetSegment = top["targetSegment"] | targetSegment;
      return true;
    }

    void addToJsonInfo(JsonObject& root) override {
      JsonObject user = root["u"];
      if (user.isNull()) user = root.createNestedObject("u");
      JsonArray infoArr = user.createNestedArray("Âm lịch");
      infoArr.add(lunarStr);
    }

    uint16_t getId() override { return USERMOD_ID_UNSPECIFIED; }
};
