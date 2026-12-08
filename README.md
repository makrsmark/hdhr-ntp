# hdhr-ntp
hdhr-ntp is an application that gets time info from a hdhomerun and writes the time to chrony sockfiles.

an example of it running

```
$ chronyc sources
MS Name/IP address         Stratum Poll Reach LastRx Last sample
===============================================================================
#- WHUT                          2   4   377    12    +59ms[  +59ms] +/-  500ms
#- WNUV                          2   4   377    12    +57ms[  +57ms] +/-  500ms
^- 2600:1700:5455:a70::7b:1      1   6    77    44    +16us[  +13us] +/-   36ms
^- 2600:4041:bf:6a10::13         2   6    77    44  +3388us[+3388us] +/- 8361us
^- 172-233-189-68.ip.linode>     2   6    77    45  -2812us[-2814us] +/-   83ms
^- 68.183.147.240                3   6    77    45   -603us[ -606us] +/-   27ms
^* <redacted>                    2   6    77    44    -18us[  -21us] +/- 1167us
^+ <redacted>                    2   6    77    46    +16us[  +14us] +/- 1067us
```

## Build
Build with `make` on macOS or Linux, and run `./build/hdhr-ntp` (optionally
followed by tuner 0 and tuner 1 channel arguments). `make test` runs the
parser and device-control tests without tuner hardware.

## Configure
The device address and chrony SOCK paths are configured in `hdhr-ntp.c`.
Configure matching SOCK refclocks in chrony; `hdhr.chrony.conf` is an example.
run `sudo cp hdhr.chrony.conf /etc/chrony/conf.d/hdhr.conf`
to copy the config into chrony on debian.

Chronyd creates the SOCK files when it starts with those refclocks configured.

If you're running into permissions issues, run
`sudo setfacl -m "u:$(whoami):w" /var/run/chrony.tuner0.sock /var/run/chrony.tuner1.sock`
to allow your user to write to the sockfile

## Resources
The vendored libhdhomerun sources are from
https://github.com/Silicondust/libhdhomerun, revision
`c265c29646ea9d34f92c6dfe863b3818653917d4`. They are licensed under
LGPL-2.1-or-later; see `vendor/libhdhomerun/LICENSE`. The build links the
library dynamically.

## License
This project is licensed under the [MIT License](LICENSE). The vendored
libhdhomerun retains its separate LGPL-2.1-or-later license.
