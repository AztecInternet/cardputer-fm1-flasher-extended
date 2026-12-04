#include "fm1pkg_cardputer_linkage.h"

namespace fm1pkg {
namespace cardputer {

const LinkageIntegration CARDPUTER_LINKAGE_INTEGRATION = {
    &portable::profile_registry,
    static_cast<RecognitionEntryPoint>(&portable::recognise_firmware),
    &portable::build_package,
};

}  // namespace cardputer
}  // namespace fm1pkg