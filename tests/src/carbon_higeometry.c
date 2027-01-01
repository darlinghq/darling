/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "carbon_hiview_check.h"
#include <math.h>

int main(void)
{
	float scale = HIGetScaleFactor();
	CHECK(isfinite(scale) && scale > 0);
	HIPoint point = CGPointMake(8, 13);
	HISize size = CGSizeMake(17, 29);
	HIRect rect = CGRectMake(point.x, point.y, size.width, size.height);

	HIPointConvert(&point, kHICoordSpace72DPIGlobal, NULL, kHICoordSpaceScreenPixel, NULL);
	HISizeConvert(&size, kHICoordSpace72DPIGlobal, NULL, kHICoordSpaceScreenPixel, NULL);
	HIRectConvert(&rect, kHICoordSpace72DPIGlobal, NULL, kHICoordSpaceScreenPixel, NULL);
	CHECK(fabs(rect.origin.x - point.x) < 0.001 && fabs(rect.size.width - size.width) < 0.001);
	HIRectConvert(&rect, kHICoordSpaceScreenPixel, NULL, kHICoordSpace72DPIGlobal, NULL);
	CHECK(fabs(rect.origin.y - 13) < 0.001 && fabs(rect.size.height - 29) < 0.001);
	return 0;
}
