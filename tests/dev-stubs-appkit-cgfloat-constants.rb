# Host test: the CGFloat constants of the AppKit dev stub hold numbers, not the
# integer value of a double's bit pattern.
# usage: ruby tests/dev-stubs-appkit-cgfloat-constants.rb [REPO_ROOT]
# The "const CGFloat NAME = VALUE;" lines are cut out of the stub, compiled with
# a 64-bit CGFloat and compared with what macOS holds.
require 'tmpdir'
require 'open3'
root = ARGV.fetch(0, File.expand_path('..', __dir__))
# The font weights are single-precision values widened to CGFloat.
EXPECTED = {
  'NSFontWeightUltraLight' => '-0.8f',
  'NSFontWeightThin' => '-0.6f',
  'NSFontWeightLight' => '-0.4f',
  'NSFontWeightRegular' => '0.0f',
  'NSFontWeightMedium' => '0.23f',
  'NSFontWeightSemibold' => '0.3f',
  'NSFontWeightBold' => '0.4f',
  'NSFontWeightHeavy' => '0.56f',
  'NSFontWeightBlack' => '0.62f',
  'NSViewNoIntrinsicMetric' => '-1.0',
}
source = File.read("#{root}/src/frameworks/dev-stubs/AppKit/src/main.m")
definitions = source.scan(/^const CGFloat \w+\s*=[^;]*;/)
checks = EXPECTED.map do |name, value|
  %(if (#{name} != #{value}) { printf("#{name} is %.17g, expected %.17g\\n", #{name}, (double)(#{value})); failed = 1; })
end
program = ['#include <stdio.h>', 'typedef double CGFloat;', *definitions,
           'int main(void) { int failed = 0;', *checks, 'return failed; }'].join("\n")
Dir.mktmpdir do |dir|
  File.write("#{dir}/test.c", program)
  output, status = Open3.capture2e(ENV.fetch('CC', 'cc'), '-o', "#{dir}/test", "#{dir}/test.c")
  abort "FAIL: the definitions do not compile\n#{output}" unless status.success?
  output, status = Open3.capture2e("#{dir}/test")
  abort "#{output}FAIL: AppKit dev stub CGFloat constants" unless status.success?
end
puts 'PASS: AppKit dev stub CGFloat constants'
