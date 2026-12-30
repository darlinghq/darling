/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#ifndef _ApplicationServices_H_
#define _ApplicationServices_H_

#include <Availability.h>
#include <CoreServices/CoreServices.h>
#include <CoreGraphics/CoreGraphics.h>
#include <CoreText/CoreText.h>
#include <ATS/ATS.h>
#include <ColorSync/ColorSync.h>
#include <HIServices/HIServices.h>
#include <FindByContent/FindByContent.h>
#include <ImageIO/ImageIO.h>
#include <QD/QD.h>
#include <ColorSyncLegacy/ColorSyncLegacy.h>
#ifndef __LP64__
#include <ColorSyncLegacy/CMApplication.h>
#include <ColorSyncLegacy/CMDeviceIntegration.h>
#include <ColorSyncLegacy/CMMComponent.h>
#include <ColorSyncLegacy/CMScriptingPlugin.h>
#endif
#include <LangAnalysis/LangAnalysis.h>
#include <PrintCore/PrintCore.h>
#include <SpeechSynthesis/SpeechSynthesis.h>

#endif
