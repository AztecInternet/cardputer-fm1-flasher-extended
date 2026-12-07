// Portable, bounded presentation of a completed read-only inspection result.
// This module formats semantic rows only. It performs no file inspection,
// recognition, device compatibility evaluation or installation action.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "inspection_service.h"

namespace inspection_presenter {

static constexpr uint8_t SECTION_COUNT = 4;
static constexpr size_t MAX_LABEL_LENGTH = 24;
static constexpr size_t MAX_VALUE_LENGTH = 192;
static constexpr uint8_t COMPONENT_DETAIL_ROWS = 12;

enum Section : uint8_t {
    SECTION_FILE = 0,
    SECTION_IDENTITY,
    SECTION_PARTS,
    SECTION_SAFETY,
};

enum Emphasis : uint8_t {
    EMPHASIS_NORMAL = 0,
    EMPHASIS_MUTED,
    EMPHASIS_VERIFIED,
    EMPHASIS_WARNING,
    EMPHASIS_ERROR,
};

enum ComponentAccessStatus : uint8_t {
    COMPONENT_ACCESS_OK = 0,
    COMPONENT_ACCESS_RECORDS_UNAVAILABLE,
    COMPONENT_ACCESS_OUT_OF_RANGE,
    COMPONENT_ACCESS_INVALID_ARGUMENT,
};

struct SourceInfo {
    const char *filename = nullptr;
    const char *path = nullptr;
};

struct Row {
    char label[MAX_LABEL_LENGTH] = {};
    char value[MAX_VALUE_LENGTH] = {};
    Emphasis emphasis = EMPHASIS_NORMAL;
    bool truncated = false;
};

// A non-owning immutable view. The result and optional source strings must
// outlive the model. This avoids duplicating the inspection report or SD catalog.
struct Model {
    const inspection::Result *result = nullptr;
    SourceInfo source;
};

bool make_model(const inspection::Result &result, const SourceInfo &source, Model *out);
bool make_model(const inspection::Result &result, Model *out);

const char *section_name(Section section);
uint8_t row_count(const Model &model, Section section);
bool row_at(const Model &model, Section section, uint8_t index, Row *out);

// On-demand verified-component presentation. These APIs are intentionally
// separate from SECTION_PARTS so its existing two-row contract remains stable.
uint8_t component_list_count(const Model &model);
ComponentAccessStatus component_list_row_at(const Model &model, uint8_t component_index, Row *out);
uint8_t component_detail_row_count(const Model &model, uint8_t component_index);
ComponentAccessStatus component_detail_row_at(const Model &model, uint8_t component_index,
                                              uint8_t row_index, Row *out);

// Bounded display helpers shared by tests and the later Phase 4.6 renderer.
bool format_size(uint32_t bytes, char *output, size_t output_size);
bool truncate_text(const char *input, char *output, size_t output_size);

constexpr uint8_t executable_action_count() { return 0; }

}  // namespace inspection_presenter