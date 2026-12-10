// Copy this file, rename the copy to secrets.h, and fill it in.
// secrets.h is listed in .gitignore, so your passwords are never uploaded to GitHub.

const char* WIFI_NAME     = "your-wifi-name";        // 2.4 GHz network (the ESP32 can't use 5 GHz)
const char* WIFI_PASSWORD = "your-wifi-password";

// Where the server runs:
//   testing at home: your laptop's IP on the same Wi-Fi (Windows: run "ipconfig", see IPv4 Address)
//   exhibition:      your server's public IP, e.g. "203.0.113.10", or its domain, e.g. "breeze.example.com"
const char* SERVER_HOST   = "192.168.1.50";
const int   SERVER_PORT   = 4210;                    // UDP port the server listens on (UDP_PORT on the server)

// A password shared with the server (BREEZE_KEY on the server). Packets with another key are ignored.
// Letters and digits only, up to 40 characters.
const char* LIVE_KEY      = "change-this-to-something-random";

// Password for uploading new code over Wi-Fi (Arduino IDE asks for it). Pick your own.
const char* OTA_PASSWORD  = "change-this-ota-password";
