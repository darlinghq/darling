/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#ifndef _ACCESSIBILITY_AXREQUEST_H_
#define _ACCESSIBILITY_AXREQUEST_H_

#import <Accessibility/AXFoundation.h>

NS_ASSUME_NONNULL_BEGIN

typedef NSString *const AXTechnology NS_SWIFT_NAME(AccessibilityTechnology) API_AVAILABLE(ios(14.0), tvos(14.0), watchos(7.0), macos(11.0));

AX_EXTERN AXTechnology AXTechnologyAutomation API_AVAILABLE(ios(18.0), tvos(18.0), watchos(11.0), macos(15.0));
AX_EXTERN AXTechnology AXTechnologyFullKeyboardAccess API_AVAILABLE(ios(18.0), tvos(18.0), watchos(11.0), macos(15.0));
AX_EXTERN AXTechnology AXTechnologyHoverText API_AVAILABLE(ios(18.0), tvos(18.0), watchos(11.0), macos(15.0));
AX_EXTERN AXTechnology AXTechnologySpeakScreen API_AVAILABLE(ios(18.0), tvos(18.0), watchos(11.0), macos(15.0));
AX_EXTERN AXTechnology AXTechnologySwitchControl API_AVAILABLE(ios(18.0), tvos(18.0), watchos(11.0), macos(15.0));
AX_EXTERN AXTechnology AXTechnologyVoiceControl API_AVAILABLE(ios(18.0), tvos(18.0), watchos(11.0), macos(15.0));
AX_EXTERN AXTechnology AXTechnologyVoiceOver API_AVAILABLE(ios(18.0), tvos(18.0), watchos(11.0), macos(15.0));
AX_EXTERN AXTechnology AXTechnologyZoom API_AVAILABLE(ios(18.0), tvos(18.0), watchos(11.0), macos(15.0));

API_AVAILABLE(ios(18.0), tvos(18.0), watchos(11.0), macos(15.0))
NS_SWIFT_NAME(AccessibilityRequest)
@interface AXRequest : NSObject <NSCopying, NSSecureCoding>
{
@private
    NSString *_technology;
}

// Darling has no assistive technology that sends requests, so this is always nil.
@property (class, nonatomic, readonly, nullable) AXRequest *currentRequest NS_SWIFT_NAME(current);
@property (nonatomic, readonly) AXTechnology technology;

@end

NS_ASSUME_NONNULL_END

#endif /* _ACCESSIBILITY_AXREQUEST_H_ */
