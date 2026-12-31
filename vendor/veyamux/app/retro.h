// VeyAmux' files write their log through this; here it is the only thing they need of the retro games' header.
#pragma once
namespace vey { void logLine(const char *format, ...) __attribute__((format(printf, 1, 2))); }
