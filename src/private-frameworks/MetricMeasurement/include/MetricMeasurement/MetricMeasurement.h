/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#import <Foundation/Foundation.h>

#import <MetricMeasurement/MXMSampleTag.h>
#import <MetricMeasurement/MXMSampleAttribute.h>
#import <MetricMeasurement/MXMSampleAttributeFilter.h>
#import <MetricMeasurement/MXMSampleFilter.h>
#import <MetricMeasurement/MXMSampleTagFilter.h>
#import <MetricMeasurement/MXMSample.h>
#import <MetricMeasurement/MXMClockSampleTag.h>
#import <MetricMeasurement/MXMOSSignpostSampleTag.h>
#import <MetricMeasurement/MXMUtilizationSampleTag.h>
#import <MetricMeasurement/MXMSampleData.h>
#import <MetricMeasurement/MXMMutableSampleData.h>
#import <MetricMeasurement/MXMMetric.h>
#import <MetricMeasurement/MXMCPUMetric.h>
#import <MetricMeasurement/MXMClockMetric.h>
#import <MetricMeasurement/MXMDiskMetric.h>
#import <MetricMeasurement/MXMMemoryMetric.h>
#import <MetricMeasurement/MXMOSSignpostMetric.h>
#import <MetricMeasurement/MXMInstrument.h>
#import <MetricMeasurement/MXMUnitCycle.h>
#import <MetricMeasurement/MXMUnitInstruction.h>
#import <MetricMeasurement/MXMUnitMemory.h>

FOUNDATION_EXPORT NSString * const MXMInstrumentOptionEnableParallelizedSampling;
FOUNDATION_EXPORT NSString * const MXMInstrumentOptionIterationCount;
FOUNDATION_EXPORT NSString * const MXMInstrumentOptionPerfdataEnabled;
FOUNDATION_EXPORT NSString * const MXMInstrumentOptionPerfdataTestName;
FOUNDATION_EXPORT NSString * const MXMInstrumentOptionPerformanceTraceConfigurations;
FOUNDATION_EXPORT NSString * const MXMInstrumentOptionPerformanceTraceEnabled;
FOUNDATION_EXPORT NSString * const MXMInstrumentOptionQuiesceCpuIdlePercent;
FOUNDATION_EXPORT NSString * const MXMInstrumentOptionQuiesceCpuIdleTimeLimit;
FOUNDATION_EXPORT NSString * const MXMInstrumentOptionScheduleKickOffOnNewThread;
FOUNDATION_EXPORT NSString * const MXMAttributeNameOSSignpostName;
FOUNDATION_EXPORT NSString * const MXMAttributeNameProcessIdentifier;
