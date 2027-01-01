// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Lê Đình Quốc Hưng (@bobbyshop-vui)

// Stub: Darling cannot read or write USD scenes. This framework exists so that the libraries that link USDKit load.

#import <Foundation/Foundation.h>
#import <darling-stub-class.h>

// The methods of these classes are not known: every message is logged and answered with nil or 0, so opening a scene fails.
DARLING_STUB_CLASS(USKData)
DARLING_STUB_CLASS(USKObjectPath)
DARLING_STUB_CLASS(USKResource)
DARLING_STUB_CLASS(USKScene)
DARLING_STUB_CLASS(USKToken)
DARLING_STUB_CLASS(USKUtility)

// The type and the values of these constants are not documented. That they are strings is a guess, and each one holds its
// own name, which keeps them distinct; do not store them in files.
#define USK_NAME(name) __attribute__((visibility("default"))) NSString *const name = @#name

USK_NAME(USKDataTypeBool);
USK_NAME(USKDataTypeDouble4x4);
USK_NAME(USKDataTypeDoubleArray);
USK_NAME(USKDataTypeFloat);
USK_NAME(USKDataTypeFloat2Array);
USK_NAME(USKDataTypeFloat3);
USK_NAME(USKDataTypeFloat3Array);
USK_NAME(USKDataTypeFloat4Array);
USK_NAME(USKDataTypeFloat4x4);
USK_NAME(USKDataTypeFloatArray);
USK_NAME(USKDataTypeInt);
USK_NAME(USKDataTypeIntArray);
USK_NAME(USKDataTypeObjectPath);
USK_NAME(USKDataTypeResourcePath);
USK_NAME(USKDataTypeString);
USK_NAME(USKDataTypeToken);
USK_NAME(USKNodeSpecifierTypeDefine);
USK_NAME(USKNodeTypeBlendShape);
USK_NAME(USKNodeTypeCapsule);
USK_NAME(USKNodeTypeCone);
USK_NAME(USKNodeTypeCube);
USK_NAME(USKNodeTypeCylinder);
USK_NAME(USKNodeTypeMaterial);
USK_NAME(USKNodeTypeMesh);
USK_NAME(USKNodeTypeSkeletalAnimation);
USK_NAME(USKNodeTypeSkeleton);
USK_NAME(USKNodeTypeSpatialAudio);
USK_NAME(USKNodeTypeSphere);
USK_NAME(USKNodeTypeTransform);
USK_NAME(USKNodeTypeUnknown);
USK_NAME(USKRoleTypeNone);
USK_NAME(USKRoleTypeNormal);
USK_NAME(USKRoleTypePoint);
USK_NAME(USKRoleTypeTextureCoordinate);
USK_NAME(USKShaderNodeTypeTextureReader);
