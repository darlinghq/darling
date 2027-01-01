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
#import <CryptoTokenKit/TKSmartCardATR.h>

NS_ASSUME_NONNULL_BEGIN

@class TKSmartCard, TKSmartCardSlot;
@class TKSmartCardPINFormat, TKSmartCardUserInteractionForSecurePINChange, TKSmartCardUserInteractionForSecurePINVerification;

typedef NS_ENUM(NSInteger, TKSmartCardSlotState) {
    TKSmartCardSlotStateMissing = 0,
    TKSmartCardSlotStateEmpty = 1,
    TKSmartCardSlotStateProbing = 2,
    TKSmartCardSlotStateMuteCard = 3,
    TKSmartCardSlotStateValidCard = 4,
} NS_SWIFT_NAME(TKSmartCardSlot.State) API_AVAILABLE(macos(10.10));

// A card reader slot.
API_AVAILABLE(macos(10.10))
@interface TKSmartCardSlot : NSObject

@property (readonly) TKSmartCardSlotState state;
// The ATR of the inserted card (nil unless the state is MuteCard or ValidCard).
@property (readonly, nullable) TKSmartCardATR *ATR;
@property (nonatomic, readonly, copy) NSString *name;
@property (nonatomic, readonly) NSInteger maxInputLength;
@property (nonatomic, readonly) NSInteger maxOutputLength;

// A card object for the inserted card; nil when the slot holds no valid card.
- (nullable TKSmartCard *)makeSmartCard;

@end

// Finds the card reader slots of the system.
API_AVAILABLE(macos(10.10))
@interface TKSmartCardSlotManager : NSObject

// Darling has no smart card service and lists no slots. It also differs from the documentation, which gives nil
// to a process without the com.apple.security.smartcard entitlement: here every process gets a manager.
@property (class, readonly, nullable) TKSmartCardSlotManager *defaultManager;
@property (readonly, copy) NSArray<NSString *> *slotNames;

- (void)getSlotWithName:(NSString *)name reply:(void (^)(TKSmartCardSlot *_Nullable slot))reply
    NS_SWIFT_NAME(getSlot(withName:reply:));
- (nullable TKSmartCardSlot *)slotNamed:(NSString *)name API_AVAILABLE(macos(10.13));

@end

// A smart card in a slot. Commands are exchanged inside a session.
API_AVAILABLE(macos(10.10))
@interface TKSmartCard : NSObject
{
    // One pointer for all private state: on the i386 slice the ivar layout is part of the binary interface.
    @private
    void *_private;
}

@property (nonatomic, readonly) TKSmartCardSlot *slot;
// NO once the card was removed or reset, after which the object is no longer usable.
@property (readonly) BOOL valid NS_SWIFT_NAME(isValid);
@property TKSmartCardProtocol allowedProtocols;
@property (readonly) TKSmartCardProtocol currentProtocol;
// Whether the card handles sensitive data; sensitive cards are reset when a session ends.
@property BOOL sensitive NS_SWIFT_NAME(isSensitive);
// Arbitrary client object kept with the card.
@property (nullable, strong) id context;

// Instruction class byte used by the sendIns methods.
@property UInt8 cla;
@property BOOL useExtendedLength;
@property BOOL useCommandChaining API_AVAILABLE(macos(10.12));

- (void)beginSessionWithReply:(void (^)(BOOL success, NSError *_Nullable error))reply;
- (void)endSession;

// An object for PIN entry on the reader; nil if the reader does not support it, as here, where there is none.
- (nullable TKSmartCardUserInteractionForSecurePINVerification *)userInteractionForSecurePINVerificationWithPINFormat:(TKSmartCardPINFormat *)PINFormat
    APDU:(NSData *)APDU PINByteOffset:(NSInteger)PINByteOffset
    NS_SWIFT_NAME(userInteractionForSecurePINVerification(_:apdu:pinByteOffset:)) API_AVAILABLE(macos(10.11));
- (nullable TKSmartCardUserInteractionForSecurePINChange *)userInteractionForSecurePINChangeWithPINFormat:(TKSmartCardPINFormat *)PINFormat
    APDU:(NSData *)APDU currentPINByteOffset:(NSInteger)currentPINByteOffset newPINByteOffset:(NSInteger)newPINByteOffset
    NS_SWIFT_NAME(userInteractionForSecurePINChange(_:apdu:currentPINByteOffset:newPINByteOffset:))
    API_AVAILABLE(macos(10.11));

// Sends a raw APDU.
- (void)transmitRequest:(NSData *)request reply:(void (^)(NSData *_Nullable response, NSError *_Nullable error))reply
    NS_SWIFT_NAME(transmit(_:reply:));

// ISO 7816 command APDU helpers; the Swift overlay wraps them with optional-friendly versions.
- (void)sendIns:(UInt8)ins p1:(UInt8)p1 p2:(UInt8)p2 data:(nullable NSData *)requestData le:(nullable NSNumber *)le
          reply:(void (^)(NSData *_Nullable replyData, UInt16 sw, NSError *_Nullable error))reply NS_REFINED_FOR_SWIFT;

- (nullable NSData *)sendIns:(UInt8)ins p1:(UInt8)p1 p2:(UInt8)p2 data:(nullable NSData *)requestData le:(nullable NSNumber *)le
                          sw:(UInt16 *)sw error:(NSError **)error NS_REFINED_FOR_SWIFT API_AVAILABLE(macos(10.12));

// Runs the block inside a session, beginning one if needed; returns the block's result.
- (BOOL)inSessionWithError:(NSError **)error executeBlock:(BOOL (^)(NSError **error))block NS_REFINED_FOR_SWIFT
    API_AVAILABLE(macos(10.12));

@end

NS_ASSUME_NONNULL_END
