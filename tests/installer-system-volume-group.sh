#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# A package whose PackageInfo has a system-volume-group-install-location is installed there, instead of at its
# install-location, when the target is the startup volume: a payload of /System content ends up under /Library/Apple.
# A target other than "/" keeps the install-location.
#
# usage: installer-system-volume-group.sh <work dir (host)> <DPREFIX of a started Darling (setuid install, PATH has darling)>
# Needs a bsdtar with xar support on the host. Cleans up what it installs, from the host side, after a shutdown.
set -u
W=$1; export DPREFIX=$2
D=Library/Apple/System/Library/PrivateFrameworks/DarlingSvgTest.framework
S=System/Library/PrivateFrameworks/DarlingSvgTest.framework
fails=0
ok() { echo "PASS: $1"; }
bad() { echo "FAIL: $1"; fails=$((fails + 1)); }
mkdir -p "$W/root/System/Library/PrivateFrameworks/DarlingSvgTest.framework"
echo marker > "$W/root/System/Library/PrivateFrameworks/DarlingSvgTest.framework/marker"
( cd "$W" && bsdtar --format odc -cf - -C root . | gzip > Payload
  cat > PackageInfo <<X
<?xml version="1.0" encoding="utf-8"?>
<pkg-info format-version="2" identifier="org.darling.test.svg" version="1.0" install-location="/" system-volume-group-install-location="/Library/Apple/" auth="root">
<payload installKBytes="1" numberOfFiles="2"/>
</pkg-info>
X
  bsdtar --format xar --options xar:compression=none -cf svg.pkg PackageInfo Payload ) || exit 2
PKG=/Volumes/SystemRoot$(realpath "$W")/svg.pkg

# the startup volume: redirected
darling shell /usr/bin/sudo /usr/sbin/installer -pkg "$PKG" -target / </dev/null > "$W/install-root.log" 2>&1
darling shutdown > /dev/null 2>&1
[ -f "$DPREFIX/$D/marker" ] && ok "installing to / puts the payload under /Library/Apple" || bad "payload not under /Library/Apple"
[ ! -e "$DPREFIX/$S" ] && ok "nothing is installed under /System" || bad "payload installed under /System"

# another target: the install-location applies
T=/tmp/svg-target-$$
darling shell /bin/mkdir -p "$T" </dev/null > /dev/null 2>&1
darling shell /usr/sbin/installer -pkg "$PKG" -target "$T" </dev/null > "$W/install-dir.log" 2>&1
[ -f "$DPREFIX/$T/$S/marker" ] && ok "a target other than / keeps the install-location" || bad "other target redirected"
darling shutdown > /dev/null 2>&1

# clean up (host side; the prefix is stopped)
rm -rf "$DPREFIX/$D" "$DPREFIX/$S" "$DPREFIX/$T" "$DPREFIX/var/db/receipts/org.darling.test.svg."*
[ $fails -eq 0 ] && echo "PASS: installer-system-volume-group"
exit $((fails != 0))
