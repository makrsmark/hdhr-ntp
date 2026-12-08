# hdhr-ntp

Build with `make` on macOS or Linux, and run `./build/hdhr-ntp` (optionally
followed by tuner 0 and tuner 1 channel arguments). `make test` runs the
parser and device-control tests without tuner hardware.

The device address and chrony SOCK paths are configured in `hdhr-ntp.c`.
Configure matching SOCK refclocks in chrony; `hdhr.chrony.conf` is an example.
The program connects directly to the device with libhdhomerun and does not
require `hdhomerun_config`.

The vendored libhdhomerun sources are from
https://github.com/Silicondust/libhdhomerun, revision
`c265c29646ea9d34f92c6dfe863b3818653917d4`. They are licensed under
LGPL-2.1-or-later; see `vendor/libhdhomerun/LICENSE`. The build links the
library dynamically.
