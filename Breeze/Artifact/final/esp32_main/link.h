// Parses the lines NodeMCU B1/B2 send:  $B1,1234,45.2,-1,-2,-3*5A
// Values: distance in cm, or -1 = nothing in front, -2 = no reply (not connected), -3 = ECHO stuck HIGH.
// Lines starting with '#' are the NodeMCU's readable debug text and are ignored.
#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

struct LinkMsg {
  uint8_t board;     // 1 or 2
  uint16_t round;
  uint8_t count;     // number of distances
  float cm[4];       // distance, or -1 / -2 / -3 (see top)
};

inline int hexVal(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;
}

// Returns true and fills msg if the line is valid (checksum, board, field count).
inline bool parseLinkLine(const char* line, LinkMsg& msg) {
  if (line[0] != '$') return false;
  const char* star = strchr(line, '*');
  if (!star || star - line < 4) return false;
  int h1 = hexVal(star[1]), h2 = hexVal(star[2]);
  if (h1 < 0 || h2 < 0) return false;
  uint8_t cs = 0;
  for (const char* p = line + 1; p < star; p++) cs ^= (uint8_t)*p;
  if (cs != (uint8_t)(h1 * 16 + h2)) return false;

  char body[64];
  size_t len = star - line - 1;
  if (len >= sizeof(body)) return false;
  memcpy(body, line + 1, len);
  body[len] = 0;

  char* save = nullptr;
  char* tok = strtok_r(body, ",", &save);
  if (!tok || tok[0] != 'B' || (tok[1] != '1' && tok[1] != '2') || tok[2]) return false;
  msg.board = tok[1] - '0';
  tok = strtok_r(nullptr, ",", &save);
  if (!tok) return false;
  msg.round = (uint16_t)strtoul(tok, nullptr, 10);
  msg.count = 0;
  while ((tok = strtok_r(nullptr, ",", &save)) != nullptr) {
    if (msg.count >= 4) return false;
    char* end;
    float v = strtof(tok, &end);
    if (end == tok || *end) return false;
    msg.cm[msg.count++] = v;
  }
  return msg.count == (msg.board == 1 ? 4 : 3);
}

// Collects bytes from one UART into lines.
struct LineReader {
  char buf[128];
  uint8_t len = 0;
  // Feed one byte; returns true when a full line is in buf.
  bool feed(char c) {
    if (c == '\r') return false;
    if (c == '\n') { buf[len] = 0; bool ok = len > 0; len = 0; return ok; }
    if (c == '$') len = 0;                 // start of a line: drop any junk before it (e.g. boot noise)
    if (len < sizeof(buf) - 1) buf[len++] = c;
    else len = 0;                          // overlong: junk
    return false;
  }
};
