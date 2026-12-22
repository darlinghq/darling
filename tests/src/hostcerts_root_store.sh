#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# The legacy trust path (the CSSM trust policy module behind SecIdentitySearch with valid-only results, and so
# security find-identity -v) trusts the roots of /System/Library/Keychains/SystemRootCertificates.keychain that
# SystemTrustSettings.plist lists. darling-hostcerts-import writes both from the certificates it handles.
#
# The test makes a throw-away CA and a code-signing identity issued by it (OpenSSL), imports the identity into a
# throw-away keychain and checks that
#   - the identity is not valid while its CA is not a system root;
#   - once the importer takes a bundle holding the CA (--bundle, the files go to their real places), it is valid, the
#     root keychain holds the CA and the trust settings list it (and the importer rebuilds nothing when run again);
# then it puts the host's roots back by running the importer's job. The guest's own roots are touched for a moment
# and restored.
#
# Contract: security(1) find-identity -v; the importer is described in src/hostcerts/darling-hostcerts-import.c.
# Prints a line for each check and PASS or FAIL at the end.
S=/usr/bin/security
IMPORTER=/usr/libexec/darling-hostcerts-import
ROOTS=/System/Library/Keychains/SystemRootCertificates.keychain
SETTINGS=/System/Library/Keychains/SystemTrustSettings.plist
failures=0
check() { if [ "$1" = ok ]; then echo "ok: $2"; else echo "FAIL: $2"; failures=$((failures + 1)); fi; }

work=$(mktemp -d /tmp/hostcerts-root-store.XXXXXX) || exit 2
cd "$work" || exit 2
kc=$HOME/Library/Keychains/hostcerts-root-store-$$.keychain-db
mkdir -p "$HOME/Library/Keychains"

cat > ca.cnf <<EOC
[req]
distinguished_name=dn
x509_extensions=v3ca
prompt=no
[dn]
CN=Darling Root Store Test CA
[v3ca]
basicConstraints=critical,CA:true
keyUsage=critical,keyCertSign,cRLSign
EOC
cat > leaf.cnf <<EOC
basicConstraints=critical,CA:false
keyUsage=critical,digitalSignature
extendedKeyUsage=critical,codeSigning
EOC
openssl req -x509 -newkey rsa:2048 -nodes -keyout ca.key -out ca.pem -days 30 -config ca.cnf 2>/dev/null
openssl req -newkey rsa:2048 -nodes -keyout leaf.key -out leaf.csr -subj "/CN=Darling Root Store Test Leaf" 2>/dev/null
openssl x509 -req -in leaf.csr -CA ca.pem -CAkey ca.key -CAcreateserial -out leaf.pem -days 30 -extfile leaf.cnf 2>/dev/null
openssl pkcs12 -export -inkey leaf.key -in leaf.pem -out id.p12 -passout pass:pw 2>/dev/null

$S create-keychain -p pw "$kc" >/dev/null
$S import id.p12 -k "$kc" -P pw -T /usr/bin/codesign >/dev/null
$S import ca.pem -k "$kc" >/dev/null

valid() { $S find-identity -v -p codesigning "$kc" 2>&1 | grep -c "^ *1 valid identities found"; }

[ "$(valid)" = 1 ] && check FAIL "the identity is not valid before its CA is a system root" || check ok "the identity is not valid before its CA is a system root"

# the files the importer writes for the CA alone, in the guest's real places; the state, cert.pem and the System
# keychain stay out of it
state=$work/state.plist
args="--bundle $work/ca.pem --state $state --cert-pem $work/cert.pem --keychain $work/system.keychain"
$IMPORTER $args
[ -s "$ROOTS" ] && [ -s "$SETTINGS" ] && check ok "the root keychain and the trust settings exist" || check FAIL "the root keychain and the trust settings exist"
[ "$(valid)" = 1 ] && check ok "the identity is valid once its CA is a system root" || check FAIL "the identity is valid once its CA is a system root"

holds() { $S find-certificate -a -c "Darling Root Store Test CA" "$ROOTS" 2>/dev/null | grep -q "Darling Root Store Test CA"; }
holds && check ok "the root keychain holds the CA" || check FAIL "the root keychain holds the CA"
hash=$(openssl x509 -in ca.pem -noout -fingerprint -sha1 | sed 's/.*=//; s/://g' | tr 'a-f' 'A-F')
grep -q "<key>$hash</key>" "$SETTINGS" && check ok "the trust settings list the CA" || check FAIL "the trust settings list the CA"

before=$(ls -l -i "$ROOTS" | awk '{print $1, $6, $7, $8}')
$IMPORTER $args
after=$(ls -l -i "$ROOTS" | awk '{print $1, $6, $7, $8}')
[ "$before" = "$after" ] && check ok "an unchanged set of certificates does not rebuild the keychain" || check FAIL "an unchanged set of certificates does not rebuild the keychain"

# the guest's own roots again: the job runs the importer without a bundle argument
$S delete-keychain "$kc" >/dev/null 2>&1
/bin/launchctl start org.darlinghq.hostcerts
for i in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15; do
	holds || break
	sleep 2
done
holds && check FAIL "the guest's own roots are back" || check ok "the guest's own roots are back"

if [ $failures = 0 ]; then echo PASS; else echo FAIL; fi
exit $failures
