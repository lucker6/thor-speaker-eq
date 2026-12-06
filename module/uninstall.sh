#!/system/bin/sh
# Mounts disappear with the next reboot; only the switch property is removed.
resetprop -p --delete persist.vendor.audio.thoreq.enable 2>/dev/null || setprop persist.vendor.audio.thoreq.enable ""
