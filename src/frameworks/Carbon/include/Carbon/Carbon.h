/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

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


#ifndef _Carbon_H_
#define _Carbon_H_

#include <ApplicationServices/ApplicationServices.h>
#include <CoreServices/CoreServices.h>
#include "CoreServices/MacTypes.h"
#include "CoreServices/FileManager.h"

#include <HIToolbox/CarbonEventsCore.h>
#include <HIToolbox/CarbonEvents.h>
#include <HIToolbox/Dialogs.h>
#include <HIToolbox/Drag.h>
#include <HIToolbox/Appearance.h>
#include <HIToolbox/MacWindows.h>
#include <HIToolbox/Controls.h>
#include <HIToolbox/ControlDefinitions.h>
#include <HIToolbox/HIDataBrowser.h>
#include <HIToolbox/HIView.h>
#include <HIToolbox/Events.h>
#include <HIToolbox/HITheme.h>
#include <HIToolbox/HIObject.h>
#include <HIToolbox/HIShape.h>
#include <HIToolbox/HIArchive.h>
#include <HIToolbox/HIToolbar.h>
#include <HIToolbox/HITextUtils.h>
#include <HIToolbox/Lists.h>
#include <HIToolbox/Keyboards.h>
#include <HIToolbox/MacApplication.h>
#include <HIToolbox/MacHelp.h>
#include <HIToolbox/MacTextEditor.h>
#include <HIToolbox/Menus.h>
#include <HIToolbox/IBCarbonRuntime.h>
#include <HIToolbox/Notification.h>
#include <HIToolbox/Scrap.h>
#include <HIToolbox/TextEdit.h>
#include <HIToolbox/TextInputSources.h>
#include <HIToolbox/TextServices.h>
#include <HIToolbox/TSMTE.h>
#include <HIToolbox/Translation.h>
#include <HIToolbox/TranslationExtensions.h>
#include <HIToolbox/TypeSelect.h>
// OpenScripting's C headers; OpenScripting.h itself also imports Foundation.
#include <OpenScripting/ASRegistry.h>
#include <OpenScripting/OSA.h>
#include <OpenScripting/OSAComp.h>
#include <OpenScripting/OSAGeneric.h>
#include <OpenScripting/AppleScript.h>
#include <OpenScripting/ASDebugging.h>

#include <CarbonSound/CarbonSound.h>
#include <CommonPanels/CommonPanels.h>
#include <HTMLRendering/HTMLRendering.h>
#include <Print/Print.h>
#include <NavigationServices/NavigationServices.h>
#include <SecurityHI/URLAccess.h>

#endif
