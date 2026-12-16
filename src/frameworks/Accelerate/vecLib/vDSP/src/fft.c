/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#pragma STDC FP_CONTRACT OFF

#include <vDSP/vDSP.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

struct OpaqueFFTSetup {
	vDSP_Length log2n;
	float* twiddleReal;
	float* twiddleImag;
};

struct vDSP_DFT_SetupStruct {
	vDSP_Length length;
	vDSP_DFT_Direction direction;
	int isReal;
};

#define VDSP_PI 3.14159265358979323846264338327950288419716939937510

static inline float u2f(uint32_t u) {
    float f;
    memcpy(&f, &u, sizeof(f));
    return f;
}

/* =========================================================================
 * Exact Q1 unpack/pack twiddle tables (cos, sin) as IEEE-754 float32 bits.
 *   - TW_Q1_1024[k] for k = 0..256 covers ALL power-of-2 sizes N = 8..1024
 *     by striding k * (1024 / N), matching Apple Accelerate to 0 ULP.
 *   - TW_Q1_640[k]  for k = 0..160 covers N = 640 (5 * 2^7) to 0 ULP.
 * ========================================================================= */

static const uint32_t TW_Q1_1024[257][2] = {
    {0x3f800000u, 0x00000000u}, {0x3f7ffec4u, 0x3bc90f88u}, {0x3f7ffb11u, 0x3c490e90u}, {0x3f7ff4e6u, 0x3c96c9b6u},
    {0x3f7fec43u, 0x3cc90ab0u}, {0x3f7fe129u, 0x3cfb49bau}, {0x3f7fd397u, 0x3d16c32cu}, {0x3f7fc38fu, 0x3d2fe007u},
    {0x3f7fb10fu, 0x3d48fb30u}, {0x3f7f9c18u, 0x3d621469u}, {0x3f7f84abu, 0x3d7b2b75u}, {0x3f7f6ac7u, 0x3d8a200au},
    {0x3f7f4e6du, 0x3d96a905u}, {0x3f7f2f9du, 0x3da3308cu}, {0x3f7f0e58u, 0x3dafb681u}, {0x3f7eea9du, 0x3dbc3ac3u},
    {0x3f7ec46du, 0x3dc8bd36u}, {0x3f7e9bc9u, 0x3dd53dbau}, {0x3f7e70b0u, 0x3de1bc2eu}, {0x3f7e4323u, 0x3dee3877u},
    {0x3f7e1324u, 0x3dfab273u}, {0x3f7de0b1u, 0x3e039503u}, {0x3f7dabccu, 0x3e09cf87u}, {0x3f7d7474u, 0x3e1008b7u},
    {0x3f7d3aacu, 0x3e164083u}, {0x3f7cfe73u, 0x3e1c76deu}, {0x3f7cbfc9u, 0x3e22abb6u}, {0x3f7c7eb0u, 0x3e28defdu},
    {0x3f7c3b28u, 0x3e2f10a3u}, {0x3f7bf531u, 0x3e354098u}, {0x3f7baccdu, 0x3e3b6ecfu}, {0x3f7b61fcu, 0x3e419b37u},
    {0x3f7b14beu, 0x3e47c5c2u}, {0x3f7ac516u, 0x3e4dee60u}, {0x3f7a7302u, 0x3e541502u}, {0x3f7a1e84u, 0x3e5a3998u},
    {0x3f79c79du, 0x3e605c13u}, {0x3f796e4eu, 0x3e667c66u}, {0x3f791298u, 0x3e6c9a80u}, {0x3f78b47bu, 0x3e72b651u},
    {0x3f7853f8u, 0x3e78cfcdu}, {0x3f77f110u, 0x3e7ee6e1u}, {0x3f778bc5u, 0x3e827dc1u}, {0x3f772417u, 0x3e8586cfu},
    {0x3f76ba07u, 0x3e888e94u}, {0x3f764d97u, 0x3e8b9507u}, {0x3f75dec6u, 0x3e8e9a22u}, {0x3f756d97u, 0x3e919ddeu},
    {0x3f74fa0bu, 0x3e94a031u}, {0x3f748422u, 0x3e97a117u}, {0x3f740bddu, 0x3e9aa086u}, {0x3f73913fu, 0x3e9d9e79u},
    {0x3f731447u, 0x3ea09ae5u}, {0x3f7294f8u, 0x3ea395c5u}, {0x3f721352u, 0x3ea68f13u}, {0x3f718f57u, 0x3ea986c4u},
    {0x3f710908u, 0x3eac7cd4u}, {0x3f708066u, 0x3eaf713au}, {0x3f6ff573u, 0x3eb263efu}, {0x3f6f6830u, 0x3eb554ecu},
    {0x3f6ed89eu, 0x3eb8442au}, {0x3f6e46beu, 0x3ebb31a1u}, {0x3f6db293u, 0x3ebe1d4au}, {0x3f6d1c1du, 0x3ec1071eu},
    {0x3f6c835eu, 0x3ec3ef16u}, {0x3f6be858u, 0x3ec6d529u}, {0x3f6b4b0cu, 0x3ec9b954u}, {0x3f6aab7bu, 0x3ecc9b8bu},
    {0x3f6a09a6u, 0x3ecf7bcbu}, {0x3f696591u, 0x3ed25a0au}, {0x3f68bf3bu, 0x3ed53642u}, {0x3f6816a8u, 0x3ed8106cu},
    {0x3f676bd8u, 0x3edae880u}, {0x3f66beccu, 0x3eddbe7au}, {0x3f660f88u, 0x3ee0924fu}, {0x3f655e0bu, 0x3ee363fbu},
    {0x3f64aa59u, 0x3ee63375u}, {0x3f63f473u, 0x3ee900b7u}, {0x3f633c5au, 0x3eebcbbbu}, {0x3f628210u, 0x3eee9479u},
    {0x3f61c597u, 0x3ef15aeau}, {0x3f6106f2u, 0x3ef41f08u}, {0x3f604621u, 0x3ef6e0cau}, {0x3f5f8327u, 0x3ef9a02du},
    {0x3f5ebe05u, 0x3efc5d28u}, {0x3f5df6beu, 0x3eff17b2u}, {0x3f5d2d53u, 0x3f00e7e4u}, {0x3f5c61c6u, 0x3f0242b2u},
    {0x3f5b941au, 0x3f039c3du}, {0x3f5ac450u, 0x3f04f484u}, {0x3f59f26au, 0x3f064b83u}, {0x3f591e6au, 0x3f07a136u},
    {0x3f584853u, 0x3f08f59bu}, {0x3f577026u, 0x3f0a48aeu}, {0x3f5695e5u, 0x3f0b9a6bu}, {0x3f55b992u, 0x3f0cead1u},
    {0x3f54db31u, 0x3f0e39dau}, {0x3f53fac2u, 0x3f0f8785u}, {0x3f531849u, 0x3f10d3cdu}, {0x3f5233c6u, 0x3f121eb0u},
    {0x3f514d3du, 0x3f13682bu}, {0x3f5064afu, 0x3f14b03au}, {0x3f4f7a1fu, 0x3f15f6dau}, {0x3f4e8d90u, 0x3f173c07u},
    {0x3f4d9f02u, 0x3f187fc0u}, {0x3f4cae79u, 0x3f19c201u}, {0x3f4bbbf8u, 0x3f1b02c5u}, {0x3f4ac77fu, 0x3f1c420cu},
    {0x3f49d112u, 0x3f1d7fd2u}, {0x3f48d8b4u, 0x3f1ebc12u}, {0x3f47de65u, 0x3f1ff6cbu}, {0x3f46e229u, 0x3f212ff9u},
    {0x3f45e403u, 0x3f22679au}, {0x3f44e3f5u, 0x3f239da9u}, {0x3f43e200u, 0x3f24d225u}, {0x3f42de28u, 0x3f26050bu},
    {0x3f41d870u, 0x3f273656u}, {0x3f40d0dau, 0x3f286605u}, {0x3f3fc767u, 0x3f299415u}, {0x3f3ebc1bu, 0x3f2ac082u},
    {0x3f3daef9u, 0x3f2beb4au}, {0x3f3ca003u, 0x3f2d146au}, {0x3f3b8f3bu, 0x3f2e3bdeu}, {0x3f3a7ca4u, 0x3f2f61a5u},
    {0x3f396842u, 0x3f3085bbu}, {0x3f385215u, 0x3f31a81du}, {0x3f373a22u, 0x3f32c8cau}, {0x3f36206cu, 0x3f33e7bcu},
    {0x3f3504f3u, 0x3f3504f3u}, {0x3f33e7bcu, 0x3f36206cu}, {0x3f32c8c9u, 0x3f373a23u}, {0x3f31a81du, 0x3f385216u},
    {0x3f3085bau, 0x3f396842u}, {0x3f2f61a4u, 0x3f3a7ca5u}, {0x3f2e3bdeu, 0x3f3b8f3bu}, {0x3f2d1469u, 0x3f3ca003u},
    {0x3f2beb49u, 0x3f3daefau}, {0x3f2ac082u, 0x3f3ebc1bu}, {0x3f299414u, 0x3f3fc767u}, {0x3f286605u, 0x3f40d0dau},
    {0x3f273655u, 0x3f41d871u}, {0x3f26050au, 0x3f42de29u}, {0x3f24d225u, 0x3f43e201u}, {0x3f239da8u, 0x3f44e3f5u},
    {0x3f226799u, 0x3f45e403u}, {0x3f212ff9u, 0x3f46e22au}, {0x3f1ff6cau, 0x3f47de66u}, {0x3f1ebc11u, 0x3f48d8b4u},
    {0x3f1d7fd1u, 0x3f49d112u}, {0x3f1c420cu, 0x3f4ac77fu}, {0x3f1b02c5u, 0x3f4bbbf8u}, {0x3f19c200u, 0x3f4cae7au},
    {0x3f187fc0u, 0x3f4d9f02u}, {0x3f173c07u, 0x3f4e8d90u}, {0x3f15f6d9u, 0x3f4f7a1fu}, {0x3f14b039u, 0x3f5064afu},
    {0x3f13682au, 0x3f514d3du}, {0x3f121eafu, 0x3f5233c7u}, {0x3f10d3cdu, 0x3f531849u}, {0x3f0f8784u, 0x3f53fac3u},
    {0x3f0e39d9u, 0x3f54db32u}, {0x3f0cead0u, 0x3f55b993u}, {0x3f0b9a6bu, 0x3f5695e5u}, {0x3f0a48aeu, 0x3f577025u},
    {0x3f08f59bu, 0x3f584853u}, {0x3f07a136u, 0x3f591e6au}, {0x3f064b82u, 0x3f59f26au}, {0x3f04f483u, 0x3f5ac450u},
    {0x3f039c3cu, 0x3f5b941bu}, {0x3f0242b0u, 0x3f5c61c7u}, {0x3f00e7e5u, 0x3f5d2d53u}, {0x3eff17b2u, 0x3f5df6beu},
    {0x3efc5d26u, 0x3f5ebe05u}, {0x3ef9a02cu, 0x3f5f8327u}, {0x3ef6e0c9u, 0x3f604622u}, {0x3ef41f05u, 0x3f6106f3u},
    {0x3ef15ae7u, 0x3f61c598u}, {0x3eee9479u, 0x3f628210u}, {0x3eebcbbbu, 0x3f633c5au}, {0x3ee900b7u, 0x3f63f473u},
    {0x3ee63374u, 0x3f64aa59u}, {0x3ee363f9u, 0x3f655e0cu}, {0x3ee0924du, 0x3f660f88u}, {0x3eddbe77u, 0x3f66becdu},
    {0x3edae881u, 0x3f676bd8u}, {0x3ed8106bu, 0x3f6816a8u}, {0x3ed53641u, 0x3f68bf3cu}, {0x3ed25a08u, 0x3f696591u},
    {0x3ecf7bc9u, 0x3f6a09a7u}, {0x3ecc9b89u, 0x3f6aab7bu}, {0x3ec9b950u, 0x3f6b4b0cu}, {0x3ec6d52au, 0x3f6be858u},
    {0x3ec3ef15u, 0x3f6c835eu}, {0x3ec1071du, 0x3f6d1c1du}, {0x3ebe1d48u, 0x3f6db293u}, {0x3ebb319fu, 0x3f6e46bfu},
    {0x3eb84427u, 0x3f6ed89eu}, {0x3eb554e9u, 0x3f6f6830u}, {0x3eb263efu, 0x3f6ff573u}, {0x3eaf713au, 0x3f708066u},
    {0x3eac7cd3u, 0x3f710908u}, {0x3ea986c3u, 0x3f718f57u}, {0x3ea68f10u, 0x3f721353u}, {0x3ea395c3u, 0x3f7294f9u},
    {0x3ea09ae2u, 0x3f731448u}, {0x3e9d9e78u, 0x3f73913fu}, {0x3e9aa086u, 0x3f740bddu}, {0x3e97a116u, 0x3f748422u},
    {0x3e94a030u, 0x3f74fa0bu}, {0x3e919ddbu, 0x3f756d98u}, {0x3e8e9a20u, 0x3f75dec7u}, {0x3e8b9504u, 0x3f764d97u},
    {0x3e888e93u, 0x3f76ba07u}, {0x3e8586ceu, 0x3f772417u}, {0x3e827dc0u, 0x3f778bc5u}, {0x3e7ee6deu, 0x3f77f111u},
    {0x3e78cfc8u, 0x3f7853f8u}, {0x3e72b64cu, 0x3f78b47bu}, {0x3e6c9a81u, 0x3f791298u}, {0x3e667c66u, 0x3f796e4eu},
    {0x3e605c13u, 0x3f79c79du}, {0x3e5a3996u, 0x3f7a1e84u}, {0x3e5414feu, 0x3f7a7302u}, {0x3e4dee5bu, 0x3f7ac516u},
    {0x3e47c5bcu, 0x3f7b14bfu}, {0x3e419b39u, 0x3f7b61fcu}, {0x3e3b6ecfu, 0x3f7baccdu}, {0x3e354097u, 0x3f7bf531u},
    {0x3e2f10a0u, 0x3f7c3b28u}, {0x3e28def9u, 0x3f7c7eb0u}, {0x3e22abb1u, 0x3f7cbfc9u}, {0x3e1c76d8u, 0x3f7cfe73u},
    {0x3e164085u, 0x3f7d3aacu}, {0x3e1008b7u, 0x3f7d7474u}, {0x3e09cf85u, 0x3f7dabccu}, {0x3e039500u, 0x3f7de0b1u},
    {0x3dfab26cu, 0x3f7e1324u}, {0x3dee386du, 0x3f7e4324u}, {0x3de1bc23u, 0x3f7e70b0u}, {0x3dd53dbbu, 0x3f7e9bc9u},
    {0x3dc8bd35u, 0x3f7ec46du}, {0x3dbc3ac1u, 0x3f7eea9du}, {0x3dafb67bu, 0x3f7f0e58u}, {0x3da33084u, 0x3f7f2f9eu},
    {0x3d96a8fbu, 0x3f7f4e6du}, {0x3d8a1ffeu, 0x3f7f6ac7u}, {0x3d7b2b77u, 0x3f7f84abu}, {0x3d621467u, 0x3f7f9c18u},
    {0x3d48fb29u, 0x3f7fb10fu}, {0x3d2fdffcu, 0x3f7fc38fu}, {0x3d16c31cu, 0x3f7fd398u}, {0x3cfb4991u, 0x3f7fe129u},
    {0x3cc90a7eu, 0x3f7fec43u}, {0x3c96c9bau, 0x3f7ff4e6u}, {0x3c490e86u, 0x3f7ffb11u}, {0x3bc90f4fu, 0x3f7ffec4u},
    {0xb33bbd2eu, 0x3f800000u}
};

static const uint32_t TW_Q1_640[161][2] = {
    {0x3f800000u, 0x00000000u}, {0x3f7ffcd7u, 0x3c20d8d3u}, {0x3f7ff35eu, 0x3ca0d6d7u}, {0x3f7fe394u, 0x3cf13d4cu},
    {0x3f7fcd79u, 0x3d20cee7u}, {0x3f7fb10fu, 0x3d48fb30u}, {0x3f7f8e56u, 0x3d712283u}, {0x3f7f654eu, 0x3d8ca1f1u},
    {0x3f7f35f9u, 0x3da0af2au}, {0x3f7f0059u, 0x3db4b86bu}, {0x3f7ec46du, 0x3dc8bd36u}, {0x3f7e8238u, 0x3ddcbd0du},
    {0x3f7e39bcu, 0x3df0b773u}, {0x3f7deafau, 0x3e0255f4u}, {0x3f7d95f4u, 0x3e0c4cf6u}, {0x3f7d3aacu, 0x3e164083u},
    {0x3f7cd925u, 0x3e20305cu}, {0x3f7c7160u, 0x3e2a1c40u}, {0x3f7c0361u, 0x3e3403f1u}, {0x3f7b8f2au, 0x3e3de731u},
    {0x3f7b14beu, 0x3e47c5c2u}, {0x3f7a9421u, 0x3e519f66u}, {0x3f7a0d54u, 0x3e5b73dcu}, {0x3f79805cu, 0x3e6542e9u},
    {0x3f78ed3cu, 0x3e6f0c4eu}, {0x3f7853f8u, 0x3e78cfcdu}, {0x3f77b493u, 0x3e814694u}, {0x3f770f11u, 0x3e862211u},
    {0x3f766377u, 0x3e8afa3eu}, {0x3f75b1c9u, 0x3e8fcefeu}, {0x3f74fa0bu, 0x3e94a031u}, {0x3f743c41u, 0x3e996dbau},
    {0x3f737871u, 0x3e9e377au}, {0x3f72ae9eu, 0x3ea2fd52u}, {0x3f71decfu, 0x3ea7bf25u}, {0x3f710908u, 0x3eac7cd4u},
    {0x3f702d4fu, 0x3eb13642u}, {0x3f6f4ba8u, 0x3eb5eb4fu}, {0x3f6e641au, 0x3eba9be1u}, {0x3f6d76aau, 0x3ebf47d7u},
    {0x3f6c835eu, 0x3ec3ef16u}, {0x3f6b8a3du, 0x3ec8917eu}, {0x3f6a8b4bu, 0x3ecd2ef4u}, {0x3f698690u, 0x3ed1c75au},
    {0x3f687c12u, 0x3ed65a92u}, {0x3f676bd8u, 0x3edae880u}, {0x3f6655e7u, 0x3edf7108u}, {0x3f653a48u, 0x3ee3f40du},
    {0x3f641901u, 0x3ee87172u}, {0x3f62f219u, 0x3eece91au}, {0x3f61c597u, 0x3ef15aeau}, {0x3f609384u, 0x3ef5c6c6u},
    {0x3f5f5be6u, 0x3efa2c91u}, {0x3f5e1ec5u, 0x3efe8c30u}, {0x3f5cdc29u, 0x3f0172c4u}, {0x3f5b941au, 0x3f039c3du},
    {0x3f5a46a0u, 0x3f05c277u}, {0x3f58f3c4u, 0x3f07e565u}, {0x3f579b8du, 0x3f0a04f8u}, {0x3f563e04u, 0x3f0c2123u},
    {0x3f54db31u, 0x3f0e39dau}, {0x3f53731fu, 0x3f104f0eu}, {0x3f5205d4u, 0x3f1260b2u}, {0x3f50935bu, 0x3f146ebau},
    {0x3f4f1bbdu, 0x3f167918u}, {0x3f4d9f02u, 0x3f187fc0u}, {0x3f4c1d35u, 0x3f1a82a5u}, {0x3f4a965eu, 0x3f1c81b9u},
    {0x3f490a87u, 0x3f1e7cf1u}, {0x3f4779bbu, 0x3f207440u}, {0x3f45e403u, 0x3f22679au}, {0x3f444969u, 0x3f2456f1u},
    {0x3f42a9f7u, 0x3f26423bu}, {0x3f4105b8u, 0x3f282969u}, {0x3f3f5cb5u, 0x3f2a0c73u}, {0x3f3daef9u, 0x3f2beb4au},
    {0x3f3bfc8fu, 0x3f2dc5e3u}, {0x3f3a4582u, 0x3f2f9c32u}, {0x3f3889dcu, 0x3f316e2du}, {0x3f36c9a9u, 0x3f333bc6u},
    {0x3f3504f3u, 0x3f3504f3u}, {0x3f333bc6u, 0x3f36c9a9u}, {0x3f316e2cu, 0x3f3889ddu}, {0x3f2f9c32u, 0x3f3a4583u},
    {0x3f2dc5e2u, 0x3f3bfc90u}, {0x3f2beb49u, 0x3f3daefau}, {0x3f2a0c72u, 0x3f3f5cb5u}, {0x3f282969u, 0x3f4105b8u},
    {0x3f26423au, 0x3f42a9f7u}, {0x3f2456f1u, 0x3f444969u}, {0x3f226799u, 0x3f45e403u}, {0x3f207440u, 0x3f4779bcu},
    {0x3f1e7cf1u, 0x3f490a88u}, {0x3f1c81b9u, 0x3f4a965eu}, {0x3f1a82a4u, 0x3f4c1d35u}, {0x3f187fc0u, 0x3f4d9f02u},
    {0x3f167918u, 0x3f4f1bbdu}, {0x3f146eb9u, 0x3f50935cu}, {0x3f1260b2u, 0x3f5205d5u}, {0x3f104f0du, 0x3f53731fu},
    {0x3f0e39d9u, 0x3f54db32u}, {0x3f0c2123u, 0x3f563e04u}, {0x3f0a04f7u, 0x3f579b8du}, {0x3f07e564u, 0x3f58f3c4u},
    {0x3f05c276u, 0x3f5a46a1u}, {0x3f039c3cu, 0x3f5b941bu}, {0x3f0172c2u, 0x3f5cdc2au}, {0x3efe8c2du, 0x3f5e1ec6u},
    {0x3efa2c8eu, 0x3f5f5be7u}, {0x3ef5c6c3u, 0x3f609385u}, {0x3ef15ae7u, 0x3f61c598u}, {0x3eece917u, 0x3f62f21au},
    {0x3ee87172u, 0x3f641901u}, {0x3ee3f40du, 0x3f653a48u}, {0x3edf7109u, 0x3f6655e7u}, {0x3edae881u, 0x3f676bd8u},
    {0x3ed65a92u, 0x3f687c12u}, {0x3ed1c759u, 0x3f698690u}, {0x3ecd2ef4u, 0x3f6a8b4bu}, {0x3ec8917eu, 0x3f6b8a3du},
    {0x3ec3ef15u, 0x3f6c835eu}, {0x3ebf47d7u, 0x3f6d76aau}, {0x3eba9be0u, 0x3f6e641au}, {0x3eb5eb4fu, 0x3f6f4ba8u},
    {0x3eb13641u, 0x3f702d4fu}, {0x3eac7cd3u, 0x3f710908u}, {0x3ea7bf24u, 0x3f71decfu}, {0x3ea2fd51u, 0x3f72ae9eu},
    {0x3e9e3779u, 0x3f737871u}, {0x3e996db9u, 0x3f743c41u}, {0x3e94a030u, 0x3f74fa0bu}, {0x3e8fcefcu, 0x3f75b1c9u},
    {0x3e8afa3du, 0x3f766378u}, {0x3e86220fu, 0x3f770f12u}, {0x3e814692u, 0x3f77b493u}, {0x3e78cfc8u, 0x3f7853f8u},
    {0x3e6f0c49u, 0x3f78ed3cu}, {0x3e6542e4u, 0x3f79805cu}, {0x3e5b73d7u, 0x3f7a0d54u}, {0x3e519f60u, 0x3f7a9421u},
    {0x3e47c5bcu, 0x3f7b14bfu}, {0x3e3de72bu, 0x3f7b8f2bu}, {0x3e3403ebu, 0x3f7c0361u}, {0x3e2a1c39u, 0x3f7c7160u},
    {0x3e203055u, 0x3f7cd925u}, {0x3e164085u, 0x3f7d3aacu}, {0x3e0c4cf7u, 0x3f7d95f4u}, {0x3e0255f4u, 0x3f7deafau},
    {0x3df0b773u, 0x3f7e39bcu}, {0x3ddcbd0du, 0x3f7e8238u}, {0x3dc8bd35u, 0x3f7ec46du}, {0x3db4b869u, 0x3f7f0059u},
    {0x3da0af28u, 0x3f7f35f9u}, {0x3d8ca1f0u, 0x3f7f654eu}, {0x3d71227eu, 0x3f7f8e56u}, {0x3d48fb29u, 0x3f7fb10fu},
    {0x3d20cedfu, 0x3f7fcd79u}, {0x3cf13d3bu, 0x3f7fe394u}, {0x3ca0d6c3u, 0x3f7ff35eu}, {0x3c20d8a8u, 0x3f7ffcd7u},
    {0xb33bbd2eu, 0x3f800000u}
};

/* =========================================================================
 * Part 1: Recursive DIT Tangent-FMA Radix-4 Complex FFT (M = 4..512)
 * ========================================================================= */

static void fft4_core(const float *ir, const float *ii, vDSP_Stride stride,
                      float *or_, float *oi, int inv) {
    float x0r = ir[0],          x0i = ii[0];
    float x1r = ir[stride],     x1i = ii[stride];
    float x2r = ir[2 * stride], x2i = ii[2 * stride];
    float x3r = ir[3 * stride], x3i = ii[3 * stride];

    float a0r = x0r + x2r, a0i = x0i + x2i;
    float a1r = x0r - x2r, a1i = x0i - x2i;
    float b0r = x1r + x3r, b0i = x1i + x3i;
    float b1r = x1r - x3r, b1i = x1i - x3i;

    or_[0] = a0r + b0r; oi[0] = a0i + b0i;
    or_[2] = a0r - b0r; oi[2] = a0i - b0i;
    if (!inv) {
        or_[1] = a1r + b1i; oi[1] = a1i - b1r;
        or_[3] = a1r - b1i; oi[3] = a1i + b1r;
    } else {
        or_[1] = a1r - b1i; oi[1] = a1i + b1r;
        or_[3] = a1r + b1i; oi[3] = a1i - b1r;
    }
}

static void fft8_core(const float *ir, const float *ii, vDSP_Stride stride,
                      float *xr, float *xi, int inv) {
    float er[4], ei[4], or_[4], oi[4];
    fft4_core(ir,          ii,          stride * 2, er,  ei, inv);
    fft4_core(ir + stride, ii + stride, stride * 2, or_, oi, inv);

    const float s2 = u2f(0x3f3504f3u); /* sqrt(2)/2 */
    xr[0] = er[0] + or_[0]; xi[0] = ei[0] + oi[0];
    xr[4] = er[0] - or_[0]; xi[4] = ei[0] - oi[0];
    if (!inv) {
        xr[2] = er[2] + oi[2]; xi[2] = ei[2] - or_[2];
        xr[6] = er[2] - oi[2]; xi[6] = ei[2] + or_[2];
        float t1r = s2 * (or_[1] + oi[1]), t1i = s2 * (oi[1] - or_[1]);
        xr[1] = er[1] + t1r; xi[1] = ei[1] + t1i;
        xr[5] = er[1] - t1r; xi[5] = ei[1] - t1i;
        float t3r = s2 * (oi[3] - or_[3]), t3i = -s2 * (or_[3] + oi[3]);
        xr[3] = er[3] + t3r; xi[3] = ei[3] + t3i;
        xr[7] = er[3] - t3r; xi[7] = ei[3] - t3i;
    } else {
        xr[2] = er[2] - oi[2]; xi[2] = ei[2] + or_[2];
        xr[6] = er[2] + oi[2]; xi[6] = ei[2] - or_[2];
        float t1r = s2 * (or_[1] - oi[1]), t1i = s2 * (oi[1] + or_[1]);
        xr[1] = er[1] + t1r; xi[1] = ei[1] + t1i;
        xr[5] = er[1] - t1r; xi[5] = ei[1] - t1i;
        float t3r = -s2 * (or_[3] + oi[3]), t3i = s2 * (or_[3] - oi[3]);
        xr[3] = er[3] + t3r; xi[3] = ei[3] + t3i;
        xr[7] = er[3] - t3r; xi[7] = ei[3] - t3i;
    }
}

static void fft_r4_rec(int M, const float *ir, const float *ii, vDSP_Stride stride,
                       float *xr, float *xi, int inv, int is_outer) {
    if (M == 4) { fft4_core(ir, ii, stride, xr, xi, inv); return; }
    if (M == 8) { fft8_core(ir, ii, stride, xr, xi, inv); return; }

    int q = M / 4;
    float f0r[128], f0i[128], f1r[128], f1i[128];
    float f2r[128], f2i[128], f3r[128], f3i[128];

    fft_r4_rec(q, ir + 0 * stride, ii + 0 * stride, stride * 4, f0r, f0i, inv, 0);
    fft_r4_rec(q, ir + 1 * stride, ii + 1 * stride, stride * 4, f1r, f1i, inv, 0);
    fft_r4_rec(q, ir + 2 * stride, ii + 2 * stride, stride * 4, f2r, f2i, inv, 0);
    fft_r4_rec(q, ir + 3 * stride, ii + 3 * stride, stride * 4, f3r, f3i, inv, 0);

    const float s2      = u2f(0x3f3504f3u);
    const float cos_pi2 = u2f(0x248d3132u);
    const float tan_pi2 = u2f(0x5a6814b4u);

    for (int k = 0; k < q; k++) {
        float a0r = f0r[k], a0i = f0i[k];

        if (k == 0) {
            if (!is_outer) {
                float t0r = a0r + f2r[0], t0i = a0i + f2i[0];
                float t1r = a0r - f2r[0], t1i = a0i - f2i[0];
                float t2r = f1r[0] + f3r[0], t2i = f1i[0] + f3i[0];
                float t3r = f1r[0] - f3r[0], t3i = f1i[0] - f3i[0];
                xr[0]     = t0r + t2r; xi[0]     = t0i + t2i;
                xr[2 * q] = t0r - t2r; xi[2 * q] = t0i - t2i;
                if (!inv) {
                    xr[q]     = t1r + t3i; xi[q]     = t1i - t3r;
                    xr[3 * q] = t1r - t3i; xi[3 * q] = t1i + t3r;
                } else {
                    xr[q]     = t1r - t3i; xi[q]     = t1i + t3r;
                    xr[3 * q] = t1r + t3i; xi[3 * q] = t1i - t3r;
                }
                continue;
            }
            /* Outer stage k = 0 runs the exact same 18-FMA butterfly with t=0, c=1, R=1
               (preserving exact IEEE-754 signed-zero behavior on all -0.0f). */
            float t1 = 0.0f, t2 = 0.0f, t3 = 0.0f;
            float c1 = 1.0f, c2 = 1.0f, R = 1.0f;
            if (inv) { t1 = -t1; t2 = -t2; t3 = -t3; }
            float u1r = fmaf(t1, f1i[0], f1r[0]), u1i = fmaf(-t1, f1r[0], f1i[0]);
            float u2r = fmaf(t2, f2i[0], f2r[0]), u2i = fmaf(-t2, f2r[0], f2i[0]);
            float u3r = fmaf(t3, f3i[0], f3r[0]), u3i = fmaf(-t3, f3r[0], f3i[0]);
            float t0r = fmaf( c2, u2r, a0r), t0i = fmaf( c2, u2i, a0i);
            float t1r = fmaf(-c2, u2r, a0r), t1i = fmaf(-c2, u2i, a0i);
            float t2r = fmaf(  R, u3r, u1r), t2i = fmaf(  R, u3i, u1i);
            float t3r = fmaf( -R, u3r, u1r), t3i = fmaf( -R, u3i, u1i);
            xr[0]     = fmaf( c1, t2r, t0r); xi[0]     = fmaf( c1, t2i, t0i);
            xr[2 * q] = fmaf(-c1, t2r, t0r); xi[2 * q] = fmaf(-c1, t2i, t0i);
            if (!inv) {
                xr[q]     = fmaf( c1, t3i, t1r); xi[q]     = fmaf(-c1, t3r, t1i);
                xr[3 * q] = fmaf(-c1, t3i, t1r); xi[3 * q] = fmaf( c1, t3r, t1i);
            } else {
                xr[q]     = fmaf(-c1, t3i, t1r); xi[q]     = fmaf( c1, t3r, t1i);
                xr[3 * q] = fmaf( c1, t3i, t1r); xi[3 * q] = fmaf(-c1, t3r, t1i);
            }
            continue;
        }

        if (k == q / 2 && !is_outer) {
            float t0r = !inv ? (a0r + f2i[k]) : (a0r - f2i[k]);
            float t0i = !inv ? (a0i - f2r[k]) : (a0i + f2r[k]);
            float t1r = !inv ? (a0r - f2i[k]) : (a0r + f2i[k]);
            float t1i = !inv ? (a0i + f2r[k]) : (a0i - f2r[k]);
            float u1r = !inv ? (f1r[k] + f1i[k]) : (f1r[k] - f1i[k]);
            float u1i = !inv ? (f1i[k] - f1r[k]) : (f1i[k] + f1r[k]);
            float u3r = !inv ? (f3r[k] - f3i[k]) : (f3r[k] + f3i[k]);
            float u3i = !inv ? (f3i[k] + f3r[k]) : (f3i[k] - f3r[k]);
            float t2r = u1r - u3r, t2i = u1i - u3i;
            float t3r = u1r + u3r, t3i = u1i + u3i;
            xr[k]         = fmaf( s2, t2r, t0r); xi[k]         = fmaf( s2, t2i, t0i);
            xr[k + 2 * q] = fmaf(-s2, t2r, t0r); xi[k + 2 * q] = fmaf(-s2, t2i, t0i);
            if (!inv) {
                xr[k + q]     = fmaf( s2, t3i, t1r); xi[k + q]     = fmaf(-s2, t3r, t1i);
                xr[k + 3 * q] = fmaf(-s2, t3i, t1r); xi[k + 3 * q] = fmaf( s2, t3r, t1i);
            } else {
                xr[k + q]     = fmaf(-s2, t3i, t1r); xi[k + q]     = fmaf( s2, t3r, t1i);
                xr[k + 3 * q] = fmaf( s2, t3i, t1r); xi[k + 3 * q] = fmaf(-s2, t3r, t1i);
            }
            continue;
        }

        double ang1 = (2.0 * VDSP_PI * (double)k) / (double)M;
        float t1, t2, t3, c1, c2, R;
        if (k == q / 2) {
            t1 = 1.0f;
            t2 = tan_pi2;
            t3 = -1.0f;
            c1 = s2;
            c2 = cos_pi2;
            R  = -1.0f;
        } else {
            t1 = (float)tan(ang1);
            t2 = (float)tan(2.0 * ang1);
            t3 = (float)tan(3.0 * ang1);
            c1 = (float)cos(ang1);
            c2 = (float)cos(2.0 * ang1);
            R  = (float)(cos(3.0 * ang1) / cos(ang1));
        }
        if (inv) { t1 = -t1; t2 = -t2; t3 = -t3; }

        float u1r = fmaf(t1, f1i[k], f1r[k]), u1i = fmaf(-t1, f1r[k], f1i[k]);
        float u2r = fmaf(t2, f2i[k], f2r[k]), u2i = fmaf(-t2, f2r[k], f2i[k]);
        float u3r = fmaf(t3, f3i[k], f3r[k]), u3i = fmaf(-t3, f3r[k], f3i[k]);

        float t0r = fmaf( c2, u2r, a0r), t0i = fmaf( c2, u2i, a0i);
        float t1r = fmaf(-c2, u2r, a0r), t1i = fmaf(-c2, u2i, a0i);
        float t2r = fmaf(  R, u3r, u1r), t2i = fmaf(  R, u3i, u1i);
        float t3r = fmaf( -R, u3r, u1r), t3i = fmaf( -R, u3i, u1i);

        xr[k]         = fmaf( c1, t2r, t0r); xi[k]         = fmaf( c1, t2i, t0i);
        xr[k + 2 * q] = fmaf(-c1, t2r, t0r); xi[k + 2 * q] = fmaf(-c1, t2i, t0i);
        if (!inv) {
            xr[k + q]     = fmaf( c1, t3i, t1r); xi[k + q]     = fmaf(-c1, t3r, t1i);
            xr[k + 3 * q] = fmaf(-c1, t3i, t1r); xi[k + 3 * q] = fmaf( c1, t3r, t1i);
        } else {
            xr[k + q]     = fmaf(-c1, t3i, t1r); xi[k + q]     = fmaf( c1, t3r, t1i);
            xr[k + 3 * q] = fmaf( c1, t3i, t1r); xi[k + 3 * q] = fmaf(-c1, t3r, t1i);
        }
    }
}

static void vdsp_fft_zip_exact(const DSPSplitComplex *C, vDSP_Stride IC,
                     unsigned int log2N, int direction) {
    if (log2N < 2 || log2N > 9) return;
    int M = 1 << log2N;
    int inv = (direction == kFFTDirection_Inverse);
    float xr[512], xi[512];
    fft_r4_rec(M, C->realp, C->imagp, IC, xr, xi, inv, 1);
    for (int i = 0; i < M; i++) {
        C->realp[i * IC] = xr[i];
        C->imagp[i * IC] = xi[i];
    }
}

static void vdsp_fft_zrip_exact(const DSPSplitComplex *C, vDSP_Stride IC,
                      unsigned int log2N, int direction) {
    if (log2N < 3 || log2N > 10) return;
    int N = 1 << log2N;
    int half = N / 2;
    int q = N / 4;
    int tw_stride = 1024 / N;
    int use_fma = (N == 8) || (IC != 1);

    float zr[512], zi[512];

    if (direction == kFFTDirection_Forward) {
        fft_r4_rec(half, C->realp, C->imagp, IC, zr, zi, 0, 1);

        float dc  = (zr[0] + zi[0]) * 2.0f;
        float nyq = (zr[0] - zi[0]) * 2.0f;
        zr[0] = dc;
        zi[0] = nyq;

        for (int k = 1; k <= q; k++) {
            int m = half - k;
            float ar = zr[k] + zr[m], ai = zi[k] - zi[m];
            float br = zi[k] + zi[m], bi = zr[m] - zr[k];
            float c = u2f(TW_Q1_1024[k * tw_stride][0]);
            float s = u2f(TW_Q1_1024[k * tw_stride][1]);
            float tr, ti;
            if (use_fma) {
                tr = fmaf(c, br, s * bi);
                ti = fmaf(c, bi, -(s * br));
            } else {
                tr = c * br + s * bi;
                ti = c * bi - s * br;
            }
            zr[k] = ar + tr; zi[k] = ai + ti;
            zr[m] = ar - tr; zi[m] = ti - ai;
        }

        for (int i = 0; i < half; i++) {
            C->realp[i * IC] = zr[i];
            C->imagp[i * IC] = zi[i];
        }
    } else {
        for (int i = 0; i < half; i++) {
            zr[i] = C->realp[i * IC];
            zi[i] = C->imagp[i * IC];
        }

        float z0r = zr[0] + zi[0];
        float z0i = zr[0] - zi[0];
        zr[0] = z0r;
        zi[0] = z0i;

        for (int k = 1; k <= q; k++) {
            int m = half - k;
            float ar = zr[k] + zr[m], ai = zi[k] - zi[m];
            float dr = zr[k] - zr[m], di = zi[k] + zi[m];
            float c = u2f(TW_Q1_1024[k * tw_stride][0]);
            float s = u2f(TW_Q1_1024[k * tw_stride][1]);
            float tr, ti;
            if (use_fma) {
                tr = fmaf(c, di, s * dr);
                ti = fmaf(c, dr, -(s * di));
            } else {
                tr = c * di + s * dr;
                ti = c * dr - s * di;
            }
            zr[k] = ar - tr; zi[k] = ai + ti;
            zr[m] = ar + tr; zi[m] = ti - ai;
        }

        float xr[512], xi[512];
        fft_r4_rec(half, zr, zi, 1, xr, xi, 1, 1);
        for (int i = 0; i < half; i++) {
            C->realp[i * IC] = xr[i];
            C->imagp[i * IC] = xi[i];
        }
    }
}

/* =========================================================================
 * Part 2: 64-byte-aligned AMX 2-step Matrix-Multiply DFT
 *         M = 320 (16 x 20) and M = 512 (16 x 32), FWD & INV
 * ========================================================================= */

static void amx_zop_fwd(int M, int C, const float *in_r, const float *in_i,
                        float *out_r, float *out_i) {
    static const int ord16[16] = {
        0, 1, 15, 2, 14, 3, 13, 4, 12, 5, 11, 6, 10, 7, 9, 8
    };

    float W16r[16][16], W16i[16][16];
    for (int k = 0; k < 16; k++) {
        for (int r = 0; r < 16; r++) {
            int idx = (k * r) & 15;
            if ((idx & 3) == 0) {
                int q = idx >> 2;
                W16r[k][r] = (q == 0) ? 1.0f : (q == 2) ? -1.0f : 0.0f;
                W16i[k][r] = (q == 1) ? -1.0f : (q == 3) ? 1.0f : 0.0f;
            } else {
                double ang = (-2.0 * VDSP_PI * (double)idx) / 16.0;
                W16r[k][r] = (float)cos(ang);
                W16i[k][r] = (float)sin(ang);
            }
        }
    }

    float WCr[32][32], WCi[32][32];
    for (int k = 0; k < C; k++) {
        WCr[k][0] = 1.0f;
        WCi[k][0] = 0.0f;
        WCr[k][C / 2] = (k & 1) ? -1.0f : 1.0f;
        WCi[k][C / 2] = 0.0f;
        for (int c = 1; c < C / 2; c++) {
            int idx = (k * c) % C;
            double ang = (-2.0 * VDSP_PI * (double)idx) / (double)C;
            float cr = (float)cos(ang);
            float ci = (float)sin(ang);
            WCr[k][c] = cr;
            WCi[k][c] = ci;
            WCr[k][C - c] = cr;
            WCi[k][C - c] = -ci;
        }
    }

    /* Step 1 (16-pt DFT along stride C) + Step 2 (twiddle W_M^(k1*c)) */
    float Ar[16][32], Ai[16][32];
    for (int k1 = 0; k1 < 16; k1++) {
        for (int c = 0; c < C; c++) {
            float sr = 0.0f, si = 0.0f;
            for (int oi = 0; oi < 16; oi++) {
                int r = ord16[oi];
                float wr = W16r[k1][r], wi = W16i[k1][r];
                float xr = in_r[r * C + c], xi = in_i[r * C + c];
                sr = fmaf( wr, xr, sr); sr = fmaf(-wi, xi, sr);
                si = fmaf( wi, xr, si); si = fmaf( wr, xi, si);
            }
            if (k1 == 0 || c == 0) {
                Ar[k1][c] = sr;
                Ai[k1][c] = si;
            } else {
                int idx = (k1 * c) % M;
                double ang = (-2.0 * VDSP_PI * (double)idx) / (double)M;
                float wc = (float)cos(ang);
                float ws = (float)sin(ang);
                Ar[k1][c] = fmaf(-ws, si, wc * sr);
                Ai[k1][c] = fmaf( ws, sr, wc * si);
            }
        }
    }

    /* Step 3 (C-pt DFT along contiguous c = 0..C-1) */
    float tmp_r[512], tmp_i[512];
    for (int k2 = 0; k2 < C; k2++) {
        for (int k1 = 0; k1 < 16; k1++) {
            float sr = 0.0f, si = 0.0f;
            for (int c = 0; c < C; c++) {
                float wr = WCr[k2][c], wi = WCi[k2][c];
                sr = fmaf(wr, Ar[k1][c], sr); sr = fmaf(-wi, Ai[k1][c], sr);
                si = fmaf(wr, Ai[k1][c], si); si = fmaf( wi, Ar[k1][c], si);
            }
            tmp_r[k2 * 16 + k1] = sr;
            tmp_i[k2 * 16 + k1] = si;
        }
    }

    memcpy(out_r, tmp_r, (size_t)M * sizeof(float));
    memcpy(out_i, tmp_i, (size_t)M * sizeof(float));
}

static void vdsp_dft_zop_exact(const float *Ir, const float *Ii,
                     float *Or, float *Oi,
                     size_t N, int direction) {
    int C;
    if (N == 320) C = 20;
    else if (N == 512) C = 32;
    else return;

    if (direction == kFFTDirection_Forward) {
        amx_zop_fwd((int)N, C, Ir, Ii, Or, Oi);
    } else {
        /* Exact conjugate-swap inverse matching Apple Accelerate AMX path */
        amx_zop_fwd((int)N, C, Ii, Ir, Oi, Or);
    }
}

static void vdsp_dft_zrop_exact(const float *Ir, const float *Ii,
                      float *Or, float *Oi,
                      size_t N, int direction) {
    if (N == 8) {
        /* vDSP_DFT_zrop(8) uses exact cos(pi/2)=0 at k=2 (unlike zrip(8)) */
        float zr[4], zi[4];
        const float s2 = u2f(0x3f3504f3u);
        if (direction == kFFTDirection_Forward) {
            fft4_core(Ir, Ii, 1, zr, zi, 0);
            float dc = (zr[0] + zi[0]) * 2.0f;
            float nyq = (zr[0] - zi[0]) * 2.0f;
            float ar = zr[1] + zr[3], ai = zi[1] - zi[3];
            float br = zi[1] + zi[3], bi = zr[3] - zr[1];
            float tr = fmaf(s2, br, s2 * bi);
            float ti = fmaf(s2, bi, -(s2 * br));
            float r2 = zr[2] * 2.0f, i2 = -zi[2] * 2.0f;
            Or[0] = dc;       Oi[0] = nyq;
            Or[1] = ar + tr;  Oi[1] = ai + ti;
            Or[2] = r2;       Oi[2] = i2;
            Or[3] = ar - tr;  Oi[3] = ti - ai;
        } else {
            zr[0] = Ir[0] + Ii[0]; zi[0] = Ir[0] - Ii[0];
            float ar = Ir[1] + Ir[3], ai = Ii[1] - Ii[3];
            float dr = Ir[1] - Ir[3], di = Ii[1] + Ii[3];
            float tr = fmaf(s2, di, s2 * dr);
            float ti = fmaf(s2, dr, -(s2 * di));
            zr[1] = ar - tr; zi[1] = ai + ti;
            zr[2] = Ir[2] * 2.0f; zi[2] = -Ii[2] * 2.0f;
            zr[3] = ar + tr; zi[3] = ti - ai;
            float xr[4], xi[4];
            fft4_core(zr, zi, 1, xr, xi, 1);
            memcpy(Or, xr, 4 * sizeof(float));
            memcpy(Oi, xi, 4 * sizeof(float));
        }
        return;
    }
    if (N == 32 || N == 64 || N == 128 || N == 256) {
        size_t half = N / 2;
        float tr[128], ti[128];
        memcpy(tr, Ir, half * sizeof(float));
        memcpy(ti, Ii, half * sizeof(float));
        DSPSplitComplex sc = { tr, ti };
        unsigned int log2n = 0;
        for (size_t n = N; n > 1; n >>= 1) log2n++;
        vdsp_fft_zrip_exact(&sc, 1, log2n, direction);
        memcpy(Or, tr, half * sizeof(float));
        memcpy(Oi, ti, half * sizeof(float));
        return;
    }

    int C;
    const uint32_t (*tw)[2];
    if (N == 640) {
        C = 20;
        tw = TW_Q1_640;
    } else if (N == 1024) {
        C = 32;
        tw = TW_Q1_1024;
    } else {
        return;
    }

    int half = (int)(N / 2);
    int q = (int)(N / 4);

    if (direction == kFFTDirection_Forward) {
        float zr[512], zi[512];
        amx_zop_fwd(half, C, Ir, Ii, zr, zi);

        float out_r[512], out_i[512];
        out_r[0] = (zr[0] + zi[0]) * 2.0f;
        out_i[0] = (zr[0] - zi[0]) * 2.0f;

        for (int k = 1; k <= q; k++) {
            int m = half - k;
            float c = u2f(tw[k][0]);
            float s = u2f(tw[k][1]);
            float kr = zr[k], ki = zi[k], mr = zr[m], mi = zi[m];
            float ar = kr + mr, ai = ki - mi;

            float rk  = fmaf(-s, kr, fmaf( s, mr, fmaf( c, mi, fmaf( c, ki,  ar))));
            float ik  = fmaf(-s, mi, fmaf(-s, ki, fmaf(-c, kr, fmaf( c, mr,  ai))));
            float rm  = fmaf( s, kr, fmaf(-s, mr, fmaf(-c, mi, fmaf(-c, ki,  ar))));
            float im_ = fmaf(-s, mi, fmaf(-s, ki, fmaf(-c, kr, fmaf( c, mr, -ai))));

            out_r[k] = rk;  out_i[k] = ik;
            out_r[m] = rm;  out_i[m] = im_;
        }

        memcpy(Or, out_r, (size_t)half * sizeof(float));
        memcpy(Oi, out_i, (size_t)half * sizeof(float));
    } else {
        float pr[512], pi[512];
        pr[0] = Ir[0] + Ii[0];
        pi[0] = Ir[0] - Ii[0];

        for (int k = 1; k <= q; k++) {
            int m = half - k;
            float c = u2f(tw[k][0]);
            float s = u2f(tw[k][1]);
            float kr = Ir[k], ki = Ii[k], mr = Ir[m], mi = Ii[m];
            float ar = kr + mr, ai = ki - mi;

            float pkr = fmaf( s, mr, fmaf(-s, kr, fmaf(-c, mi, fmaf(-c, ki,  ar))));
            float pmr = fmaf(-s, mr, fmaf( s, kr, fmaf( c, mi, fmaf( c, ki,  ar))));
            float pki = fmaf(-s, mi, fmaf(-s, ki, fmaf(-c, mr, fmaf( c, kr,  ai))));
            float pmi = fmaf(-s, mi, fmaf(-s, ki, fmaf(-c, mr, fmaf( c, kr, -ai))));

            pr[k] = pkr; pi[k] = pki;
            pr[m] = pmr; pi[m] = pmi;
        }

        amx_zop_fwd(half, C, pi, pr, Oi, Or);
    }
}


/* =========================================================================
 * General radix-2 FFT fallback & public vDSP_fft_* / vDSP_DFT_* entry points
 * ========================================================================= */

FFTSetup vDSP_create_fftsetup(vDSP_Length __Log2n, FFTRadix __Radix)
{
	// Only radix 2 lengths are implemented; failing is the documented way to refuse.
	if (__Radix != kFFTRadix2 || __Log2n >= 31)
		return NULL;

	FFTSetup setup = malloc(sizeof(*setup));
	if (!setup)
		return NULL;

	const size_t size = (size_t) 1 << __Log2n;
	const size_t count = size / 2 + 1;

	setup->log2n = __Log2n;
	setup->twiddleReal = malloc(count * sizeof(float));
	setup->twiddleImag = malloc(count * sizeof(float));

	if (!setup->twiddleReal || !setup->twiddleImag)
	{
		vDSP_destroy_fftsetup(setup);
		return NULL;
	}

	for (size_t k = 0; k < count; k++)
	{
		const double angle = -2.0 * M_PI * (double) k / (double) size;
		setup->twiddleReal[k] = (float) cos(angle);
		setup->twiddleImag[k] = (float) sin(angle);
	}
	return setup;
}

void vDSP_destroy_fftsetup(FFTSetup __setup)
{
	if (!__setup)
		return;
	free(__setup->twiddleReal);
	free(__setup->twiddleImag);
	free(__setup);
}

// In-place unscaled radix 2 transform of 2^log2m complex values.
static void complexFFT(const float* twR, const float* twI, vDSP_Length setupLog2,
                       float* re, float* im, long stride, vDSP_Length log2m, int direction)
{
	const size_t m = (size_t) 1 << log2m;

	for (size_t i = 1, j = 0; i < m; i++)
	{
		size_t bit = m >> 1;
		for (; j & bit; bit >>= 1)
			j ^= bit;
		j ^= bit;

		if (i < j)
		{
			const long a = (long) i * stride, b = (long) j * stride;
			const float tr = re[a], ti = im[a];
			re[a] = re[b];
			im[a] = im[b];
			re[b] = tr;
			im[b] = ti;
		}
	}

	const float sign = direction > 0 ? 1.0f : -1.0f;

	for (vDSP_Length stage = 1; stage <= log2m; stage++)
	{
		const size_t span = (size_t) 1 << stage;
		const size_t half = span / 2;
		const size_t step = twR ? (((size_t) 1 << setupLog2) / span) : 0;

		for (size_t start = 0; start < m; start += span)
		{
			for (size_t k = 0; k < half; k++)
			{
				float wr, wi;
				if (twR)
				{
					wr = twR[k * step];
					wi = sign * twI[k * step];
				}
				else
				{
					const double ang = (direction > 0 ? -2.0 : 2.0) * VDSP_PI * (double) k / (double) span;
					wr = (float) cos(ang);
					wi = (float) sin(ang);
				}
				const long a = (long) (start + k) * stride, b = (long) (start + k + half) * stride;
				const float tr = re[b] * wr - im[b] * wi;
				const float ti = re[b] * wi + im[b] * wr;

				re[b] = re[a] - tr;
				im[b] = im[a] - ti;
				re[a] += tr;
				im[a] += ti;
			}
		}
	}
}

void vDSP_fft_zip(FFTSetup __Setup, const DSPSplitComplex* __C, vDSP_Stride __IC, vDSP_Length __Log2N, FFTDirection __Direction)
{
	if (!__Setup || !__C || __Log2N > __Setup->log2n)
		return;
	if (__Log2N == 0)
		return;
	if (__Log2N >= 2 && __Log2N <= 9)
	{
		vdsp_fft_zip_exact(__C, __IC, (unsigned int) __Log2N, __Direction);
		return;
	}
	complexFFT(__Setup->twiddleReal, __Setup->twiddleImag, __Setup->log2n,
	           __C->realp, __C->imagp, (long) __IC, __Log2N, __Direction);
}

void vDSP_fft_zrip(FFTSetup __Setup, const DSPSplitComplex* __C, vDSP_Stride __IC, vDSP_Length __Log2N, FFTDirection __Direction)
{
	if (!__Setup || !__C || __Log2N == 0 || __Log2N > __Setup->log2n)
		return;

	if (__Log2N >= 3 && __Log2N <= 10)
	{
		vdsp_fft_zrip_exact(__C, __IC, (unsigned int) __Log2N, __Direction);
		return;
	}

	float* const re = __C->realp;
	float* const im = __C->imagp;
	const long s = __IC;
	const size_t m = (size_t) 1 << (__Log2N - 1);
	const size_t step = ((size_t) 1 << __Setup->log2n) >> __Log2N;

	if (__Direction == kFFTDirection_Forward)
	{
		complexFFT(__Setup->twiddleReal, __Setup->twiddleImag, __Setup->log2n,
		           re, im, s, __Log2N - 1, kFFTDirection_Forward);

		const float z0r = re[0], z0i = im[0];
		re[0] = 2.0f * (z0r + z0i);
		im[0] = 2.0f * (z0r - z0i);

		for (size_t k = 1; k <= m / 2; k++)
		{
			const long a = (long) k * s, b = (long) (m - k) * s;
			const float sumR = re[a] + re[b], sumI = im[a] - im[b];
			const float difR = re[a] - re[b], difI = im[a] + im[b];
			const float wr = __Setup->twiddleReal[k * step], wi = __Setup->twiddleImag[k * step];

			const float tr = wr * difI + wi * difR;
			const float ti = wi * difI - wr * difR;

			re[a] = sumR + tr;
			im[a] = sumI + ti;
			if (a != b)
			{
				re[b] = sumR - tr;
				im[b] = ti - sumI;
			}
		}
	}
	else
	{
		const float dc = re[0], nyquist = im[0];
		re[0] = dc + nyquist;
		im[0] = dc - nyquist;

		for (size_t k = 1; k <= m / 2; k++)
		{
			const long a = (long) k * s, b = (long) (m - k) * s;
			const float sumR = re[a] + re[b], sumI = im[a] - im[b];
			const float difR = re[a] - re[b], difI = im[a] + im[b];
			const float wr = __Setup->twiddleReal[k * step], wi = -__Setup->twiddleImag[k * step];

			const float tr = -(wr * difI + wi * difR);
			const float ti = wr * difR - wi * difI;

			re[a] = sumR + tr;
			im[a] = sumI + ti;
			if (a != b)
			{
				re[b] = sumR - tr;
				im[b] = ti - sumI;
			}
		}

		complexFFT(__Setup->twiddleReal, __Setup->twiddleImag, __Setup->log2n,
		           re, im, s, __Log2N - 1, kFFTDirection_Inverse);
	}
}

/* Validate Apple-supported DFT length: N = f * 2^n with f in {1, 3, 5, 15}. */
static int dft_decompose_length(vDSP_Length N, vDSP_Length* out_f, unsigned int* out_log2p)
{
	if (N == 0)
		return 0;
	unsigned int p = 0;
	vDSP_Length rem = N;
	while ((rem & 1) == 0)
	{
		rem >>= 1;
		p++;
	}
	if (rem != 1 && rem != 3 && rem != 5 && rem != 15)
		return 0;
	*out_f = rem;
	*out_log2p = p;
	return 1;
}

/* General mixed-radix (f * 2^p, f in {1, 3, 5, 15}) complex DFT fallback. */
static void dft_zop_general(const float* Ir, const float* Ii, float* Or, float* Oi,
                            vDSP_Length N, vDSP_DFT_Direction dir)
{
	vDSP_Length f = 1;
	unsigned int log2p = 0;
	if (!dft_decompose_length(N, &f, &log2p))
		return;

	const size_t P = (size_t) 1 << log2p;
	float* tr = (float*) malloc(N * sizeof(float));
	float* ti = (float*) malloc(N * sizeof(float));
	float* out_r = (float*) malloc(N * sizeof(float));
	float* out_i = (float*) malloc(N * sizeof(float));
	if (!tr || !ti || !out_r || !out_i)
	{
		free(tr); free(ti); free(out_r); free(out_i);
		return;
	}

	const double sign = (dir == vDSP_DFT_FORWARD) ? -2.0 : 2.0;

	/* f independent radix-2 FFTs of size P on stride-f subsequences */
	for (vDSP_Length r = 0; r < f; r++)
	{
		float* sub_r = tr + r * P;
		float* sub_i = ti + r * P;
		for (size_t m = 0; m < P; m++)
		{
			sub_r[m] = Ir[m * f + r];
			sub_i[m] = Ii[m * f + r];
		}
		if (log2p >= 2 && log2p <= 9)
		{
			DSPSplitComplex sc = { sub_r, sub_i };
			vdsp_fft_zip_exact(&sc, 1, log2p, (int) dir);
		}
		else if (log2p > 0)
		{
			complexFFT(NULL, NULL, 0, sub_r, sub_i, 1, log2p, (int) dir);
		}
	}

	if (f == 1)
	{
		memcpy(Or, tr, N * sizeof(float));
		memcpy(Oi, ti, N * sizeof(float));
	}
	else
	{
		/* Combine f subsequences with twiddles W_N^(r * k) */
		for (size_t k = 0; k < N; k++)
		{
			size_t k_mod = k & (P - 1);
			double sr = 0.0, si = 0.0;
			for (vDSP_Length r = 0; r < f; r++)
			{
				double vr = (double) tr[r * P + k_mod];
				double vi = (double) ti[r * P + k_mod];
				if (r == 0 || k == 0)
				{
					sr += vr;
					si += vi;
				}
				else
				{
					double ang = sign * VDSP_PI * (double) ((r * k) % N) / (double) N;
					double c = cos(ang), s = sin(ang);
					sr += vr * c - vi * s;
					si += vr * s + vi * c;
				}
			}
			out_r[k] = (float) sr;
			out_i[k] = (float) si;
		}
		memcpy(Or, out_r, N * sizeof(float));
		memcpy(Oi, out_i, N * sizeof(float));
	}

	free(tr); free(ti); free(out_r); free(out_i);
}

/* General real DFT fallback for arbitrary even N = f * 2^p. */
static void dft_zrop_general(const float* Ir, const float* Ii, float* Or, float* Oi,
                             vDSP_Length N, vDSP_DFT_Direction dir)
{
	const size_t half = (size_t) (N / 2);
	float* zr = (float*) malloc(half * sizeof(float));
	float* zi = (float*) malloc(half * sizeof(float));
	if (!zr || !zi)
	{
		free(zr); free(zi);
		return;
	}

	if (dir == vDSP_DFT_FORWARD)
	{
		dft_zop_general(Ir, Ii, zr, zi, half, vDSP_DFT_FORWARD);
		const float z0r = zr[0], z0i = zi[0];
		Or[0] = 2.0f * (z0r + z0i);
		Oi[0] = 2.0f * (z0r - z0i);

		for (size_t k = 1; k <= half / 2; k++)
		{
			const size_t m = half - k;
			const double ang = -2.0 * VDSP_PI * (double) k / (double) N;
			const float wr = (float) cos(ang), wi = (float) sin(ang);
			const float sumR = zr[k] + zr[m], sumI = zi[k] - zi[m];
			const float difR = zr[k] - zr[m], difI = zi[k] + zi[m];
			const float tr = wr * difI + wi * difR;
			const float ti = wi * difI - wr * difR;
			Or[k] = sumR + tr;
			Oi[k] = sumI + ti;
			if (k != m)
			{
				Or[m] = sumR - tr;
				Oi[m] = ti - sumI;
			}
		}
	}
	else
	{
		const float dc = Ir[0], nyq = Ii[0];
		zr[0] = dc + nyq;
		zi[0] = dc - nyq;
		for (size_t k = 1; k <= half / 2; k++)
		{
			const size_t m = half - k;
			const double ang = 2.0 * VDSP_PI * (double) k / (double) N;
			const float wr = (float) cos(ang), wi = (float) sin(ang);
			const float sumR = Ir[k] + Ir[m], sumI = Ii[k] - Ii[m];
			const float difR = Ir[k] - Ir[m], difI = Ii[k] + Ii[m];
			const float tr = -(wr * difI + wi * difR);
			const float ti = wr * difR - wi * difI;
			zr[k] = sumR + tr;
			zi[k] = sumI + ti;
			if (k != m)
			{
				zr[m] = sumR - tr;
				zi[m] = ti - sumI;
			}
		}
		dft_zop_general(zr, zi, Or, Oi, half, vDSP_DFT_INVERSE);
	}

	free(zr);
	free(zi);
}

vDSP_DFT_Setup vDSP_DFT_zop_CreateSetup(vDSP_DFT_Setup __Previous, vDSP_Length __Length, vDSP_DFT_Direction __Direction)
{
	(void) __Previous;
	if (__Direction != vDSP_DFT_FORWARD && __Direction != vDSP_DFT_INVERSE)
		return NULL;
	vDSP_Length f = 0;
	unsigned int log2p = 0;
	if (!dft_decompose_length(__Length, &f, &log2p) || __Length < 4)
		return NULL;

	vDSP_DFT_Setup s = (vDSP_DFT_Setup) malloc(sizeof(*s));
	if (!s)
		return NULL;
	s->length = __Length;
	s->direction = __Direction;
	s->isReal = 0;
	return s;
}

vDSP_DFT_Setup vDSP_DFT_zrop_CreateSetup(vDSP_DFT_Setup __Previous, vDSP_Length __Length, vDSP_DFT_Direction __Direction)
{
	(void) __Previous;
	if (__Direction != vDSP_DFT_FORWARD && __Direction != vDSP_DFT_INVERSE)
		return NULL;
	vDSP_Length f = 0;
	unsigned int log2p = 0;
	if (!dft_decompose_length(__Length, &f, &log2p) || __Length < 8 || log2p < 1)
		return NULL;

	vDSP_DFT_Setup s = (vDSP_DFT_Setup) malloc(sizeof(*s));
	if (!s)
		return NULL;
	s->length = __Length;
	s->direction = __Direction;
	s->isReal = 1;
	return s;
}

void vDSP_DFT_DestroySetup(vDSP_DFT_Setup __Setup)
{
	free(__Setup);
}

void vDSP_DFT_Execute(vDSP_DFT_Setup __Setup, const float* __Ir, const float* __Ii, float* __Or, float* __Oi)
{
	if (!__Setup || !__Ir || !__Ii || !__Or || !__Oi)
		return;

	const vDSP_Length N = __Setup->length;
	const vDSP_DFT_Direction dir = __Setup->direction;

	if (!__Setup->isReal)
	{
		if (N == 320 || N == 512)
		{
			vdsp_dft_zop_exact(__Ir, __Ii, __Or, __Oi, N, (int) dir);
			return;
		}
		dft_zop_general(__Ir, __Ii, __Or, __Oi, N, dir);
	}
	else
	{
		if (N == 8 || N == 32 || N == 64 || N == 128 || N == 256 || N == 640 || N == 1024)
		{
			vdsp_dft_zrop_exact(__Ir, __Ii, __Or, __Oi, N, (int) dir);
			return;
		}
		if (N == 16 || N == 512)
		{
			const size_t half = (size_t) (N / 2);
			float tr[256], ti[256];
			memcpy(tr, __Ir, half * sizeof(float));
			memcpy(ti, __Ii, half * sizeof(float));
			DSPSplitComplex sc = { tr, ti };
			vdsp_fft_zrip_exact(&sc, 1, (N == 16) ? 4u : 9u, (int) dir);
			memcpy(__Or, tr, half * sizeof(float));
			memcpy(__Oi, ti, half * sizeof(float));
			return;
		}
		dft_zrop_general(__Ir, __Ii, __Or, __Oi, N, dir);
	}
}
