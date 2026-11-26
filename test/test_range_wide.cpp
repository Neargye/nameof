// Licensed under the MIT License <http://opensource.org/licenses/MIT>.
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Daniil Goncharov <neargye@gmail.com>.

#include <climits>
#define NAMEOF_ENUM_RANGE_MIN LLONG_MIN
#define NAMEOF_ENUM_RANGE_MAX UINT_MAX
#include <nameof.hpp>

enum class Byte : signed char { First = SCHAR_MIN, Last = SCHAR_MAX };

static_assert(nameof::nameof_enum(Byte::First) == "First");
static_assert(nameof::nameof_enum(Byte::Last) == "Last");

int main() {}
