// ─────────────────────────────────────────────────────────────
//  User configuration / 用户配置
//  Edit this file before flashing. 烧录前请修改本文件。
// ─────────────────────────────────────────────────────────────
#pragma once

// Wi-Fi access point opened by the sorter (statistics web page at http://1.2.3.4)
// 分拣机开启的 Wi-Fi 热点（统计网页地址 http://1.2.3.4）
//
// CHANGE THE PASSWORD before using the machine anywhere but your own desk.
// The password is also shown on the OLED (menu → WiFi), so you will not lose it.
// 除自用外请务必修改密码。密码会显示在 OLED 上（菜单 → WiFi），不用担心忘记。
//
// WPA2 requires 8–63 characters. / WPA2 要求 8–63 个字符。
#define CFG_AP_SSID "Magic_Sorter"
#define CFG_AP_PASS "12345678"
