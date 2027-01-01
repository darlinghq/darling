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

@implementation NSExpression (CloudKit)

- (id)CKExpressionValue
{
    switch (self.expressionType) {
        case NSConstantValueExpressionType:
            return self.constantValue;
        case NSKeyPathExpressionType:
            return self.keyPath;
        case NSVariableExpressionType:
            return self.variable;
        case NSAggregateExpressionType: {
            NSMutableArray *values = [NSMutableArray array];
            for (NSExpression *element in self.collection) {
                if (element.expressionType != NSConstantValueExpressionType)
                    break;
                [values addObject:element.constantValue ?: [NSNull null]];
            }
            if (values.count == [self.collection count])
                return [values copy];
            break;
        }
        default:
            break;
    }
    [NSException raise:NSInvalidArgumentException format:@"CloudKit has no value for an expression of class %@", [self class]];
    return nil;
}

@end
