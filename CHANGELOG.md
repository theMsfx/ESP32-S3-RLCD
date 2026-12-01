# Changelog

All notable changes to this project are documented here.
The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and the project uses [Semantic Versioning](https://semver.org/).

## [1.0.0] - 2026-12-01

### Added
- Clock (NTP, timezone and DST derived from the forecast location) with weekday and date.
- Current weather: temperature, condition, humidity, wind, location name.
- 4-day forecast with min/max temperature and precipitation probability.
- Automatic location via IP geolocation.
- Inverted (light-on-dark) rendering, switchable via `INVERT_DISPLAY`.
- Serial diagnostics (Wi-Fi, location, HTTP/JSON errors).
