// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Lubos Dolezel
#ifndef _CS_FILE_CONTENT_H
#define _CS_FILE_CONTENT_H

#include <string>

// Where the content of the file at path is: see FileManager.cpp
const std::string& fsContentPath(const std::string& path);

#endif
