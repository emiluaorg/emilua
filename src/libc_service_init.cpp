// Copyright (c) 2026 Vinícius dos Santos Oliveira
// SPDX-License-Identifier: MIT OR BSL-1.0

#include <emilua/ambient_authority.hpp>

namespace {

struct libc_service_initializer
{
    libc_service_initializer()
    {
        emilua::has_libc_service = true;
    }
} libc_service_initializer_instance;

} // namespace
