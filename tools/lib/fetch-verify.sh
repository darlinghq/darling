# Shared by tools/*-toolchain/build.sh: host checks, and a download that must match pinned checksums.
# Source it; it only defines functions. df and free are called by name, so a test can shadow them
# with exported shell functions.

die() { echo "$(basename "$0"): $*" >&2; exit 1; }

avail_disk_mb() { LC_ALL=C df -Pm "$1" | awk 'NR == 2 { print $4 }'; }
avail_mem_mb() { LC_ALL=C free -m | awk '/^Mem:/ { print $7 }'; }

# require_resources LABEL MIN_DISK_MB MIN_MEM_MB DIR...: each DIR needs MIN_DISK_MB free, and the host MIN_MEM_MB available.
require_resources() {
	local label=$1 min_disk=$2 min_mem=$3 dir avail
	shift 3
	for dir in "$@"; do
		avail=$(avail_disk_mb "$dir")
		[[ $avail =~ ^[0-9]+$ ]] || die "cannot read the free disk space of $dir"
		((avail >= min_disk)) || die "$label needs $min_disk MB free on $dir, only $avail MB is"
	done
	avail=$(avail_mem_mb)
	[[ $avail =~ ^[0-9]+$ ]] || die "cannot read the available memory"
	((avail >= min_mem)) || die "$label needs $min_mem MB of available memory, only $avail MB is"
}

need_tools() {
	local tool
	for tool in "$@"; do
		command -v "$tool" >/dev/null || die "missing host tool: $tool"
	done
}

file_hash() { # algorithm file
	"$1sum" <"$2" | cut -d' ' -f1
}

# verify_tarball FILE SHA256 SHA512
verify_tarball() {
	[[ $(file_hash sha256 "$1") == "$2" ]] || return 1
	[[ $(file_hash sha512 "$1") == "$3" ]] || return 1
}

# fetch_verified TARBALL SHA256 SHA512 MAX_BYTES URL...: keeps an existing TARBALL that matches, otherwise takes
# the first URL that serves a file with both checksums. Needs curl, sha256sum and sha512sum.
fetch_verified() {
	local tar=$1 sha256=$2 sha512=$3 max_bytes=$4 url part
	shift 4
	mkdir -p "$(dirname "$tar")"
	if [[ -e $tar ]]; then
		verify_tarball "$tar" "$sha256" "$sha512" || die "checksum mismatch for the existing $tar; inspect it and remove it yourself"
		echo "fetch: $tar already present and verified"
		return
	fi
	part=$tar.part
	for url in "$@"; do
		echo "fetch: $url"
		if ! curl --fail --silent --show-error --location --proto '=https' --proto-redir '=https' --tlsv1.2 \
			--retry 3 --connect-timeout 30 --max-time 900 --max-filesize "$max_bytes" --output "$part" "$url"; then
			rm -f "$part"
			continue
		fi
		if verify_tarball "$part" "$sha256" "$sha512"; then
			mv "$part" "$tar"
			echo "fetch: verified sha256 and sha512 of $tar"
			return
		fi
		rm -f "$part"
		echo "fetch: checksum mismatch for $url" >&2
	done
	die "no mirror served a $(basename "$tar") with the pinned checksums"
}
