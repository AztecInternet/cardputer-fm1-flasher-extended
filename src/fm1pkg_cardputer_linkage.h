#pragma once

#include "fm1pkg_stream_builder.h"

namespace fm1pkg {
namespace cardputer {

using RegistryEntryPoint = portable::RegistryView (*)();
using RecognitionEntryPoint = bool (*)(fw::Stream &, portable::RecognitionReport *,
                                       StreamWorkspace *, char *, size_t);
using BuilderEntryPoint = bool (*)(fw::Stream &, const portable::Profile &, ByteWriter *,
                                   uint64_t, portable::PackageBuildPlan *,
                                   portable::PackageBuilderWorkspace *, char *, size_t);

// Immutable Cardputer integration table. Keeping the actual shared entry-point
// addresses here makes both the registry and recognizer reachable from retained
// application code without allocating a workspace or performing recognition at
// startup.
struct LinkageIntegration {
    RegistryEntryPoint registry;
    RecognitionEntryPoint recognise;
    BuilderEntryPoint build;
};

extern const LinkageIntegration CARDPUTER_LINKAGE_INTEGRATION;

}  // namespace cardputer
}  // namespace fm1pkg