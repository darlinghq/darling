# Copyright (C) 2026 Lubos Dolezel

"""Compare the graph job's API notes with its declarations and implementation."""

from pathlib import Path
import re
import sys

facts = Path(sys.argv[1]).read_text().split("# 7. ", 1)[1].split("\n#", 1)[0]
class_name, header_name = re.match(r"(\w+) \(([^,]+),", facts).groups()
superclass, protocol = re.search(r"^- (\w+), (\w+)\.", facts, re.M).groups()
properties = re.search(r"Readwrite NSUInteger (.*?); (\w+) \((MPSGraph\w+)", facts)
expected_properties = {name.strip(): "NSUInteger" for name in properties[1].split(",")}
expected_properties[properties[2]] = properties[3]

graph = Path(sys.argv[2]) / "src/frameworks/MetalPerformanceShadersGraph"
header = (graph / "include" / header_name).read_text()
implementation = (graph / "src/MPSGraphImToColOps.m").read_text()
umbrella = (graph / "include/MetalPerformanceShadersGraph/MetalPerformanceShadersGraph.h").read_text()
cmake = (graph / "CMakeLists.txt").read_text()

# The notes describe the two overloads by their arguments.
factory = "descriptorWithKernelWidth:kernelHeight:strideInX:strideInY:dilationRateInX:dilationRateInY:"
padding = "paddingLeft:paddingRight:paddingTop:paddingBottom:"
expected = {
    ("+", factory + padding + "dataLayout:"),
    ("+", factory + "dataLayout:"),
    ("-", "setExplicitPaddingWithPaddingLeft:paddingRight:paddingTop:paddingBottom:"),
    ("-", "imToColWithSourceTensor:descriptor:name:"),
    ("-", "colToImWithSourceTensor:outputShape:descriptor:name:"),
}


def selectors(source):
    methods = re.findall(r"^([+-])\s*\([^\n()]+\)\s*(.*?)(?=\{|;)", source, re.M | re.S)
    return {(kind, "".join(re.findall(r"\b\w+:", decl)) or decl.strip()) for kind, decl in methods}


missing = []
if f"@interface {class_name} : {superclass} <{protocol}>" not in header:
    missing.append(f"{class_name} declaration, superclass or protocol")
if f"@implementation {class_name}" not in implementation:
    missing.append(f"{class_name} implementation")
if f"#import <{header_name}>" not in umbrella or f"include/{header_name}" not in cmake:
    missing.append(f"{header_name} build registration")
for text, label in ((header, "header"), (implementation, "implementation")):
    missing.extend(f"{label} {kind}{name}" for kind, name in sorted(expected - selectors(text)))
if ("-", "copyWithZone:") not in selectors(implementation):
    missing.append("NSCopying copyWithZone:")
for name, type_name in expected_properties.items():
    if not re.search(rf"@property\s*\([^)]*\breadwrite\b[^)]*\)\s*{type_name}\s+{name}\s*;", header):
        missing.append(f"property {type_name} {name}")
    syntheses = re.findall(r"@synthesize([^;]+);", implementation)
    if not any(re.search(rf"\b{name}\s*=", synthesis) for synthesis in syntheses):
        missing.append(f"accessors for {name}")

print("\n".join(missing + [f"{len(missing)} missing"]))
sys.exit(bool(missing))
