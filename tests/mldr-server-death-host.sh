#!/bin/bash
# Kills the darlingserver of a private prefix without a PID namespace (nothing else ends the processes there) and
# checks that no process of the prefix is left: once exactly while a new thread waits for its check-in, and several
# times while a program creates threads in a loop.
#
#   mldr-server-death-host.sh <darling> <mldr_server_death guest binary>
#
# Only processes below the private server are signalled.
set -u
darling=$(command -v "$1") || exit 1
# a setuid launcher ignores DARLING_NONROOT and would make a PID namespace, whose end kills everything by itself
run=(setpriv --no-new-privs "$darling")
binary=$(readlink -f "$2") || exit 1
work=$(mktemp -d) || exit 1
export DPREFIX="$work/prefix" DARLING_NONROOT=1
unset DARLING_ROOTLESS
failed=0

# the process $1 and all below it
tree() {
	local child
	echo "$1"
	for child in $(cat /proc/"$1"/task/*/children 2>/dev/null); do
		tree "$child"
	done
}

# the darlingserver of the private prefix (the launcher names the prefix in its arguments)
find_server() {
	local proc
	for proc in /proc/[0-9]*; do
		[[ $(cat "$proc/comm" 2>/dev/null) == darlingserver ]] || continue
		tr '\0' '\n' < "$proc/cmdline" 2>/dev/null | grep -qxF -- "$DPREFIX" && echo "${proc#/proc/}" && return
	done
}

# the process below the server that runs the guest program (the pid it prints is the container's, not the host's)
find_guest() {
	local pid
	for pid in $(tree "$1"); do
		[[ $(cat "/proc/$pid/comm" 2>/dev/null) != bash ]] &&
			tr '\0' ' ' < "/proc/$pid/cmdline" 2>/dev/null | grep -qF -- "${binary##*/}" && echo "$pid" && return
	done
}

running() {
	local state
	state=$(sed 's/.*) //' "/proc/$1/stat" 2>/dev/null) && [[ $state != Z* ]]
}

round() {
	local mode=$1 name=$2 client guest server pid left i all
	rm -f "$work/go"
	"${run[@]}" shell "/Volumes/SystemRoot$binary" "$mode" "/Volumes/SystemRoot$work/go" </dev/null >"$work/$name.log" 2>&1 &
	client=$!
	guest=
	for ((i = 0; i < 600; i++)); do
		guest=$(sed -n 's/^pid \([0-9]*\).*/\1/p' "$work/$name.log")
		[[ -n $guest ]] && break
		sleep 0.1
	done
	server=$(find_server)
	if [[ -z $guest || -z $server ]]; then
		echo "FAIL $name: the guest program or its server was not found"
		cat "$work/$name.log"
		# whatever did start
		[[ -n $server ]] && kill -KILL $(tree "$server") 2>/dev/null
		kill "$client" 2>/dev/null
		failed=1
		return
	fi

	if [[ $mode == checkin ]]; then
		guest=$(find_guest "$server")
		if [[ -z $guest ]]; then
			echo "FAIL $name: the guest program's process was not found"
			failed=1
		fi
		sleep 1
		local before=$(ls "/proc/$guest/task" | wc -l)
		# the stopped server leaves the new thread waiting in its check-in
		kill -STOP "$server"
		touch "$work/go"
		for ((i = 0; i < 100; i++)); do
			[[ $(ls "/proc/$guest/task" | wc -l) -gt $before ]] && break
			sleep 0.1
		done
		if [[ $i == 100 ]]; then
			echo "FAIL $name: no new thread appeared"
			failed=1
		fi
		sleep 1
	else
		sleep "0.$((RANDOM % 9 + 1))"
	fi

	all=$(tree "$server")
	# without this the check below would prove nothing (NSpid has one number outside PID namespaces)
	if awk '$1 == "NSpid:" && NF > 2 { found = 1 } END { exit !found }' $(printf '/proc/%s/status ' $all) 2>/dev/null; then
		echo "FAIL $name: the prefix runs in a PID namespace"
		failed=1
	fi
	kill -KILL "$server"
	for ((i = 0; i < 50; i++)); do
		left=
		for pid in $all; do
			running "$pid" && left+=" $pid"
		done
		[[ -z $left ]] && break
		sleep 0.1
	done
	if [[ -n $left ]]; then
		echo "FAIL $name: still running 5 s after the server died:"
		for pid in $left; do
			echo "  $pid $(tr '\0' ' ' < "/proc/$pid/cmdline" 2>/dev/null)"
		done
		kill -KILL $left 2>/dev/null
		failed=1
	else
		echo "PASS $name: all $(echo $all | wc -w) processes ended"
	fi
	kill "$client" 2>/dev/null
	wait "$client" 2>/dev/null
}

round checkin checkin
for n in 1 2 3 4 5; do
	round loop "loop$n"
done

if [[ $failed == 0 ]]; then
	rm -rf "$work"
else
	echo "logs: $work"
fi
exit "$failed"
