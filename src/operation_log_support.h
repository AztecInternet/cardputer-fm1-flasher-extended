#pragma once

#include "engine.h"
#include "installation_log.h"

namespace operation_log_support {

bool begin(installation_log::Recorder *recorder, const char *operation_type,
           const jl::Info *info = nullptr, const char *input_filename = nullptr);
void device(installation_log::Recorder *recorder, const jl::Info &info);
void finish(installation_log::Recorder *recorder, const char *outcome);

}  // namespace operation_log_support