# Host test: build vDSPTest.c under ASan and UBSan and run it.
# usage: ruby tests/vdsp-sanitized.rb [REPO_ROOT]
# Same sources and expected values as the plain build in the header of vDSPTest.c; the sanitizers add
# pointer-overflow checks for negative strides and bounds checks on every kernel. Skips (exit 0) when the
# sanitizer runtimes are not installed.
require 'tmpdir'
require 'open3'
root = ARGV.fetch(0, File.expand_path('..', __dir__))
vdsp = "#{root}/src/frameworks/Accelerate/vecLib/vDSP"
Dir.mktmpdir('vdsp-sanitized-') do |dir|
  # every source of the library, so that a new file cannot be forgotten here
  srcs = Dir["#{vdsp}/src/*.c"].sort
  flags = ['-O1', '-g', '-fsanitize=address,undefined', '-fno-sanitize-recover=undefined', '-w']
  out, st = Open3.capture2e('clang', *flags, "-I#{vdsp}/include", "#{vdsp}/tests/vDSPTest.c", *srcs, '-lm', '-o', "#{dir}/vDSPTest")
  unless st.success?
    probe = File.join(dir, 'probe.c')
    File.write(probe, "int main(void){return 0;}\n")
    _, ok = Open3.capture2e('clang', *flags, probe, '-o', "#{dir}/probe")
    if ok.success?
      abort out
    else
      puts 'SKIP: clang with ASan/UBSan runtimes is not available'
      exit 0
    end
  end
  out, st = Open3.capture2e('timeout', '120', "#{dir}/vDSPTest", rlimit_core: 0)
  puts out
  abort 'vDSPTest failed under ASan/UBSan' unless st.success?
end
