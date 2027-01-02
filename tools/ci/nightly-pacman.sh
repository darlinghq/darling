# Sourced in an Arch or Arch Linux ARM container: pacman_sync <package>...
pacman_sync() {
	local options=(-Syu --noconfirm --needed)
	if [[ $ID = archarm ]]; then
		pacman-key --init
		pacman-key --populate archlinuxarm
		# a container has no use for the kernel of the root file system, and pacman's download
		# sandbox and free space check do not work in one
		options+=(--disable-sandbox --ignore 'linux-aarch64,linux-firmware*')
		sed -i 's/^CheckSpace/#CheckSpace/' /etc/pacman.conf
	fi
	pacman "${options[@]}" "$@"
}
