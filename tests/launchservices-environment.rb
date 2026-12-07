# Execute the production environment merge with controlled CF adapters: the requested variables are set on
# top of the caller's environment, entries that are not strings are skipped and an empty name is a parameter error.
require 'tmpdir'
source = File.read(File.expand_path('../src/frameworks/CoreServices/src/LaunchServices/LaunchServices.cpp', __dir__))
block = source[/static bool copyUTF8String.*?(?=\nOSStatus LSOpenApplication\()/m]
abort 'environment helpers missing' unless block
Dir.mktmpdir('ls-environment') do |dir|
  code = <<~'CPP'
    #include <algorithm>
    #include <cassert>
    #include <cstring>
    #include <string>
    #include <vector>
    #include <utility>
    using CFIndex = long;
    constexpr int kCFStringEncodingUTF8 = 1, noErr = 0, paramErr = -50;
    using OSStatus = int;
    struct String { std::string bytes; bool converts = true; int type = 1; };
    using CFStringRef = const String*;
    using CFTypeRef = const void*;
    using Dictionary = std::vector<std::pair<String,String>>;
    using CFDictionaryRef = const Dictionary*;
    int CFGetTypeID(CFTypeRef value) { return static_cast<const String*>(value)->type; }
    int CFStringGetTypeID() { return 1; }
    CFIndex CFStringGetLength(CFStringRef value) { return value->bytes.size(); }
    CFIndex CFStringGetMaximumSizeForEncoding(CFIndex length, int) { return length*3; }
    bool CFStringGetCString(CFStringRef value, char *buffer, CFIndex capacity, int) {
      if (!value->converts || capacity <= (CFIndex)value->bytes.size()) return false;
      memcpy(buffer, value->bytes.c_str(), value->bytes.size()+1); return true;
    }
    CFIndex CFDictionaryGetCount(CFDictionaryRef dict) { return dict->size(); }
    void CFDictionaryGetKeysAndValues(CFDictionaryRef dict, const void **keys, const void **values) {
      for (size_t i = 0; i < dict->size(); ++i) { keys[i] = &(*dict)[i].first; values[i] = &(*dict)[i].second; }
    }
    char name_path[] = "PATH=/usr/bin", name_display[] = "WAYLAND_DISPLAY=wayland-1", name_old[] = "OVERRIDE=old";
    char *caller_environment[] = { name_path, name_display, name_old, nullptr };
    char ***_NSGetEnviron() { static char **env = caller_environment; return &env; }
  CPP
  code += block
  code += <<~'CPP'

    using Entries = std::vector<std::string>;
    static Entries merge(const Dictionary &dict) { Entries out; assert(mergeEnvironment(&dict, out) == noErr); return out; }
    static OSStatus status(const Dictionary &dict) { Entries out; return mergeEnvironment(&dict, out); }
    static String text(const char *bytes) { String s; s.bytes = bytes; return s; }
    int main() {
      const Entries caller = {"PATH=/usr/bin", "WAYLAND_DISPLAY=wayland-1", "OVERRIDE=old"};
      // an empty dictionary changes nothing
      assert(merge({}) == caller);
      // a new variable is added, a named one is replaced in place, the others stay
      Dictionary dict = { {text("KEY"), text("value")}, {text("OVERRIDE"), text("new")} };
      Entries expected = {"PATH=/usr/bin", "WAYLAND_DISPLAY=wayland-1", "OVERRIDE=new", "KEY=value"};
      assert(merge(dict) == expected);
      // a name that only starts like another one does not replace it
      dict = { {text("PAT"), text("x")} };
      expected = {"PATH=/usr/bin", "WAYLAND_DISPLAY=wayland-1", "OVERRIDE=old", "PAT=x"};
      assert(merge(dict) == expected);
      // multibyte text and an empty value
      dict = { {text("猫"), text("é 🐈")}, {text("EMPTY"), text("")} };
      expected = {"PATH=/usr/bin", "WAYLAND_DISPLAY=wayland-1", "OVERRIDE=old", "猫=é 🐈", "EMPTY="};
      assert(merge(dict) == expected);
      // an entry whose name or value is not a string (or does not convert) is skipped, as on macOS 10.14.4
      for (int skipped = 0; skipped < 4; ++skipped) {
        String key = text("KEY"), value = text("value");
        if (skipped == 0) key.converts = false;
        if (skipped == 1) value.converts = false;
        if (skipped == 2) key.type = 2;
        if (skipped == 3) value.type = 2;
        dict = { {text("GOOD"), text("1")}, {key, value} };
        expected = {"PATH=/usr/bin", "WAYLAND_DISPLAY=wayland-1", "OVERRIDE=old", "GOOD=1"};
        assert(merge(dict) == expected);
      }
      // an empty name is a parameter error
      dict = { {text("GOOD"), text("1")}, {text(""), text("value")} };
      assert(status(dict) == paramErr);
      // a name with '=' is passed on as it is
      dict = { {text("A=B"), text("value")} };
      expected = {"PATH=/usr/bin", "WAYLAND_DISPLAY=wayland-1", "OVERRIDE=old", "A=B=value"};
      assert(merge(dict) == expected);
    }
  CPP
  File.write("#{dir}/probe.cpp",code)
  system('clang++','-std=c++11','-fsanitize=address,undefined',"#{dir}/probe.cpp",'-o',"#{dir}/probe",exception:true)
  system("#{dir}/probe",exception:true)
end
puts 'PASS: environment merge over the caller, in-place replacement, multibyte text, skipped and rejected entries'
