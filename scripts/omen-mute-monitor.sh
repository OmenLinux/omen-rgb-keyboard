#!/bin/bash
# Keep the keyboard mute LED in sync with the default audio sink.
#
# The original loop ran `wpctl` ten times a second forever. Each iteration
# forks a process and keeps the CPU from idling, which is measurable on
# battery. Wait for PipeWire/PulseAudio events instead, with a slow poll as
# a fallback when the pulse compatibility tools are not installed.

SYSFS="/sys/devices/platform/omen-rgb-keyboard/rgb_zones/mute_state"

# Check if we can write (requires udev rules to be installed)
if [ ! -w "$SYSFS" ]; then
	echo "Cannot write to $SYSFS. Install udev rules: sudo ./install-udev-rules.sh" >&2
	exit 1
fi

command -v wpctl >/dev/null || { echo "wpctl not found" >&2; exit 1; }

last=""
first=true

update_mute_state() {
	local output state

	output=$(wpctl get-volume @DEFAULT_AUDIO_SINK@ 2>&1) || return 1
	[ -n "$output" ] || return 1

	if echo "$output" | grep -q "\[MUTED\]"; then
		state="1"
	else
		state="0"
	fi

	if [ "$first" = true ] || [ "$state" != "$last" ]; then
		if ! printf '%s\n' "$state" > "$SYSFS"; then
			echo "omen-mute-monitor: failed to write $state to $SYSFS" >&2
		fi
		last="$state"
		first=false
	fi
}

if command -v pactl >/dev/null 2>&1; then
	while true; do
		update_mute_state
		# Mute, volume and default sink changes all surface as sink,
		# server or card events. Other event types are irrelevant.
		pactl subscribe 2>/dev/null | while IFS= read -r event; do
			case "$event" in
			*"on sink"*|*"on server"*|*"on card"*)
				update_mute_state
				;;
			esac
		done
		# PipeWire restarted or the monitor was killed; reconnect.
		echo "omen-mute-monitor: pactl subscribe ended, reconnecting" >&2
		sleep 1
	done
else
	# No pactl: fall back to polling, still ten times cheaper than before.
	while true; do
		update_mute_state
		sleep 1
	done
fi
