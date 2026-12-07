#!/usr/bin/python2.7
# This file is part of Darling.
# 
# Copyright (C) 2020 Lubos Dolezel
# 
# Darling is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
# 
# Darling is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
# 
# You should have received a copy of the GNU General Public License
# along with Darling.  If not, see <http://www.gnu.org/licenses/>.

import urllib2
import json
import tempfile
import os
import subprocess
import sys

# The Darling distribution cache mirrors Apple's software update catalog. Package
# URLs there are generated from the catalog, so they stay valid when Apple rotates
# the opaque download paths; never hardcode swcdn.apple.com URLs here.
DARLINGHQ_API = "https://swdistcache.darlinghq.org/api/v1/products/by-tag?tag=DTCommandLineTools"

# Product key of the Command Line Tools release we install: CLT 26.6, the release
# for the macOS version Darling reports (26.x, see SystemVersion.plist), whose SDK and
# tools are the ones software built on that version expects. The API returns matching
# products in unspecified order, so pick by key rather than by position.
CLT_PRODUCT_KEY = "140-17812"
CLT_VERSION = "26.6"

def download_file(url, dest):
	"""Download a file with progress indication."""
	f = urllib2.urlopen(url)
	info = f.info()
	total = int(info.get("Content-Length", 0))
	downloaded = 0
	block_size = 64 * 1024

	with open(dest, "wb") as localfile:
		while True:
			chunk = f.read(block_size)
			if not chunk:
				break
			localfile.write(chunk)
			downloaded += len(chunk)
			if total > 0:
				pct = downloaded * 100 / total
				sys.stdout.write("\r  %d%% (%d / %d bytes)" % (pct, downloaded, total))
				sys.stdout.flush()
	sys.stdout.write("\n")

def get_cache_dir():
	home = os.environ.get("HOME", "")
	if not home or not os.path.exists(home):
		user = os.environ.get("USER", "darling")
		if os.path.exists("/Volumes/SystemRoot/home/" + user):
			home = "/Volumes/SystemRoot/home/" + user
		else:
			home = "/Users/" + user
	return os.path.join(home, ".cache", "darling")

def install_from_urls(package_urls):
	"""Download and install a list of .pkg URLs."""
	tempdir = tempfile.mkdtemp()
	# Every release names its packages alike, so each one is cached in a directory of its own
	cache_dir = os.path.join(get_cache_dir(), "clt-" + CLT_PRODUCT_KEY)

	if not os.path.exists(cache_dir):
		try:
			os.makedirs(cache_dir)
		except Exception as e:
			print("Could not create cache directory " + cache_dir + ": " + str(e))

	for url in package_urls:
		fname = os.path.basename(url)
		fullpath = tempdir + "/" + fname
		cachepath = cache_dir + "/" + fname

		if os.path.exists(cachepath):
			print("Found " + fname + " in local cache.")
			import shutil
			shutil.copy2(cachepath, fullpath)
		else:
			print("Downloading " + fname + "...")
			try:
				download_file(url, fullpath)
				if os.path.exists(cache_dir):
					print("Caching " + fname + "...")
					import shutil
					shutil.copy2(fullpath, cachepath)
			except Exception as e:
				print("Download failed: " + str(e))
				return 1

		print("Installing " + fname + "...")
		exitCode = subprocess.call(["sudo", "installer", "-pkg", fullpath, "-target", "/"])

		if exitCode != 0:
			print("Installation failed with exit code " + str(exitCode))
			return 1

		os.remove(fullpath)

	os.rmdir(tempdir)
	return 0

def get_package_urls():
	"""Look up the CLT package URLs in the darlinghq distribution cache."""
	resp = urllib2.urlopen(DARLINGHQ_API)
	products = json.loads(resp.read())

	for product in products:
		if product.get('key') == CLT_PRODUCT_KEY:
			return [pkg['url'] for pkg in product['packages']]

	raise Exception("product " + CLT_PRODUCT_KEY + " not offered by " + DARLINGHQ_API
		+ " (got: " + ", ".join(p.get('key', '?') for p in products) + ")")

# ---- main ----

print("You are about to download and install Apple Command Line Tools " + CLT_VERSION)
print("covered by the following license:")
print("https://www.apple.com/legal/sla/docs/xcode.pdf\n")

if os.environ.get("AUTO_ACCEPT_LICENSE") == "1":
	print("License auto-accepted via AUTO_ACCEPT_LICENSE environment variable.")
else:
	while True:
		resp = raw_input("Do you agree with the terms of the license? (y/n) ")
		if resp == "y":
			break
		elif resp == "n":
			exit(1)

print("\nLooking up Command Line Tools " + CLT_VERSION + "...")

try:
	package_urls = get_package_urls()
except Exception as e:
	print("Could not retrieve the package list: " + str(e))
	exit(1)

rc = install_from_urls(package_urls)

if rc == 0:
	print("\nInstallation complete!")
else:
	print("\nInstallation failed.")
	exit(1)

