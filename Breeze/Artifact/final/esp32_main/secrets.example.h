// Copy this file to secrets.h and fill it in. secrets.h is git-ignored: never commit it.
#pragma once

// Venue Wi-Fi first, 4G MiFi backup second. ESP32 joins whichever is in range.
#define WIFI1_SSID "venue-wifi"
#define WIFI1_PASS "password"
#define WIFI2_SSID "mifi-backup"
#define WIFI2_PASS "password"

// Supabase project (Settings -> API). Use the anon / publishable key, never the service_role key.
#define SUPABASE_URL "https://YOUR-PROJECT.supabase.co"
#define SUPABASE_KEY "YOUR-ANON-KEY"
