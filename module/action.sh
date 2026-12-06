#!/system/bin/sh
# KernelSU action button: toggle the speaker EQ (no reboot needed).
PROP=persist.vendor.audio.thoreq.enable
if [ "$(getprop $PROP)" = "0" ]; then
    setprop $PROP 1
    echo "Thor Speaker EQ: ON"
else
    setprop $PROP 0
    echo "Thor Speaker EQ: OFF"
fi
