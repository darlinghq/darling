import std/[os, sequtils, strutils]

version = "3.33.0"
author = "BybyLang contributors"
description = "BybyLang ahead-of-time compiler and GPU runtime"
license = "MIT"
srcDir = "."
bin = @["bybylang"]
requires "nim >= 2.0.0"

# The installed compiler uses these sources and backend assets for AOT builds.
installDirs = @["backends", "micro_kernel"]
installFiles = @[
  "LICENSE", "bybylang.nim", "diag.nim", "distributed.nim", "distributed_lan.nim",
  "gpubackend.nim", "mapped_file.nim", "micro_kernel.nim", "probe.nim",
  "probe_data.nim", "probe_weights.nim", "static_check.nim"
]

when defined(windows):
  proc configurePath(binDir: string) =
    # Preserve existing PATH entries and the registry value type.
    putEnv("BYBYLANG_NIMBLE_BIN", binDir)
    exec "powershell.exe -NoProfile -NonInteractive -Command \"" &
      "$ErrorActionPreference = 'Stop'; $bin = $env:BYBYLANG_NIMBLE_BIN; " &
      "$key = [Microsoft.Win32.Registry]::CurrentUser.CreateSubKey('Environment'); " &
      "$path = [string]$key.GetValue('Path', '', 'DoNotExpandEnvironmentNames'); " &
      "if (($path -split ';' | ForEach-Object { " &
      "[Environment]::ExpandEnvironmentVariables($_).TrimEnd('\\') }) " &
      "-notcontains $bin.TrimEnd('\\')) { " &
      "$kind = if ($key.GetValueNames() -contains 'Path') { $key.GetValueKind('Path') } " &
      "else { [Microsoft.Win32.RegistryValueKind]::ExpandString }; " &
      "if ($path -and -not $path.EndsWith(';')) { $path += ';' }; " &
      "$key.SetValue('Path', $path + $bin, $kind) }\""
else:
  proc appendPathSetup(profile, setup: string) =
    if fileExists(profile) and setup in readFile(profile):
      return
    mkDir(profile.parentDir)
    exec "printf '%s' " & quoteShell("\n" & setup) & " >> " & quoteShell(profile)

  proc configurePath(binDir: string) =
    let homeDir = getHomeDir()
    let entry =
      if cmpPaths(binDir, homeDir / ".nimble" / "bin") == 0: "\"$HOME/.nimble/bin\""
      else: quoteShell(binDir)
    let comment = "# Add the Nimble bin directory for BybyLang\n"
    let setup = comment & "case \":${PATH-}:\" in\n" &
      "  *:" & entry & ":*) ;;\n" &
      "  *) export PATH=\"${PATH:+$PATH:}\"" & entry & " ;;\n" &
      "esac\n"

    case getEnv("SHELL").extractFilename
    of "zsh":
      let zdotdir = getEnv("ZDOTDIR")
      let configDir = if zdotdir.len > 0: zdotdir else: homeDir
      appendPathSetup(configDir / ".zshrc", setup)
    of "bash":
      var loginProfile = homeDir / ".profile"
      for name in [".bash_profile", ".bash_login"]:
        if fileExists(homeDir / name):
          loginProfile = homeDir / name
          break
      appendPathSetup(loginProfile, setup)
      appendPathSetup(homeDir / ".bashrc", setup)
    of "fish":
      let fishSetup = comment & "if not contains -- " & entry & " $PATH\n" &
        "    set -gx PATH $PATH " & entry & "\nend\n"
      appendPathSetup(getConfigDir() / "fish" / "config.fish", fishSetup)
    else:
      appendPathSetup(homeDir / ".profile", setup)

after install:
  let packageStore = thisDir().parentDir
  let nimbleDir = packageStore.parentDir
  let homeDir = getHomeDir()
  let binDir = nimbleDir / "bin"
  # Nimble also runs this hook for project-local and custom-prefix installs.
  # Only persist the bin directory for a global install.
  if packageStore.lastPathPart in ["pkgs", "pkgs2"] and
      (getEnv("NIMBLE_DIR").len == 0 or cmpPaths(nimbleDir, homeDir / ".nimble") == 0):
    if not getEnv("PATH").split(PathSep).anyIt(cmpPaths(it, binDir) == 0):
      try:
        configurePath(binDir)
        echo "BybyLang: PATH updated for new terminal sessions."
      except CatchableError as error:
        echo "BybyLang: Add ", binDir, " to PATH (", error.msg, ")."
