-- Breeze Point: database tables for ESP32 A uploads.
-- Supabase dashboard -> SQL Editor -> paste this -> Run.

create table if not exists readings (
  id          bigserial primary key,
  ts          timestamptz not null,   -- when it was measured (UTC; show in WIB on the website)
  sensor      text not null,          -- S1..S7
  cell        text,                   -- A1..D6, from CELLS[] in config.h
  fan         text,                   -- F1..F7
  distance_cm real,                   -- filtered distance; only logged while someone is within 150 cm
  fan_pct     smallint,               -- fan speed at that moment, 0-100
  received_at timestamptz default now()
);
create index if not exists readings_ts_idx on readings (ts);

create table if not exists heartbeat (
  id              bigserial primary key,
  ts              timestamptz not null,
  uptime_s        integer,
  wifi_ssid       text,
  wifi_rssi       smallint,
  link_b1_ok      boolean,
  link_b2_ok      boolean,
  lines_b1        integer,
  lines_b2        integer,
  lines_bad       integer,
  dropped_records integer,
  queued_records  integer,
  received_at     timestamptz default now()
);

-- The ESP32 uses the public (anon) key: it may only add rows, never change or delete them.
-- Anyone may read: the data has no personal information and the live website needs it.
alter table readings  enable row level security;
alter table heartbeat enable row level security;
create policy "device can insert readings"  on readings  for insert to anon with check (true);
create policy "anyone can read readings"    on readings  for select to anon using (true);
create policy "device can insert heartbeat" on heartbeat for insert to anon with check (true);
create policy "anyone can read heartbeat"   on heartbeat for select to anon using (true);
