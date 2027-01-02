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

#include <Foundation/Foundation.h>

extern NSString * const AVFragmentedMovieTrackSegmentsDidChangeNotification API_AVAILABLE(macos(10.10));
extern NSString * const AVFragmentedMovieTrackTimeRangeDidChangeNotification API_AVAILABLE(macos(10.10));
extern NSString * const AVFragmentedMovieTrackTotalSampleDataLengthDidChangeNotification API_DEPRECATED("Use AVFragmentedMovieTrackTimeRangeDidChangeNotification or AVFragmentedMovieTrackSegmentsDidChangeNotification", macos(10.10, 10.11));

@interface AVFragmentedMovieTrack : NSObject

@end
