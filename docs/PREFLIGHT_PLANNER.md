# Universal immutable preflight planner

`src/preflight.h` and `src/preflight.cpp` implement Task 004D's bounded,
read-only planning layer. The planner consumes existing artifact inspection,
recognition and recipe data plus independently supplied target, trust, binding,
capability, backup and recovery evidence.

It either returns a bounded descriptive plan for a future executor or a blocked
outcome with bounded diagnostics. It performs no hashing, authentication,
hardware probing, firmware-byte loading, filesystem access, network access,
USB communication, OTA transfer, flash erase, flash write, backup capture,
restore, verification I/O, post-install action or UI work.

`OUTCOME_READY_FOR_FUTURE_EXECUTOR` means only that the supplied evidence and
descriptions passed this planner's checks. It is not permission for current
firmware to install anything, and no executor is implemented by this task.

## Authority separation

The implemented boundary remains:

1. Artifact inspection describes structure and supported integrity results.
2. Recognition describes identity and role claims, evidence and ambiguity.
3. A recipe describes requirements and permitted operation shapes.
4. Preflight independently checks and binds concrete inputs into a descriptive
   plan.
5. A future backend may execute only a plan accepted under its own integration
   and authority policy.
6. Runtime verification and recovery remain future responsibilities.

Recognition confidence never grants authority. Recipe structural validity never
grants authority. A `recipe::TrustClaim`, including one whose state says
`TRUST_VERIFIED`, remains descriptive and cannot satisfy preflight trust by
itself.

## Public API

The primary call is:

```cpp
preflight::Inputs inputs{
    artifact_report,
    recognition_report,
    recipe_definition,
    optional_trust_claim,
    artifact_binding,
    recipe_trust,
    target,
    capabilities,
    backup,
    recovery,
    source_bindings,
    source_binding_count,
};

preflight::Plan result;
char error[128];
bool api_ok = preflight::plan(inputs, &result, error, sizeof(error));
```

`false` is reserved for an invalid API call, currently a null plan destination.
Planning refusal is a valid API result with a blocked `Outcome` and one or more
`Diagnostic` records.

The public outcomes are:

- `OUTCOME_READY_FOR_FUTURE_EXECUTOR`;
- `OUTCOME_BLOCKED_INVALID_INPUT`;
- `OUTCOME_BLOCKED_UNBOUND_ARTIFACT`;
- `OUTCOME_BLOCKED_UNTRUSTED_RECIPE`;
- `OUTCOME_BLOCKED_INCOMPATIBLE_TARGET`;
- `OUTCOME_BLOCKED_UNSAFE_MEMORY`;
- `OUTCOME_BLOCKED_MISSING_BACKEND`;
- `OUTCOME_BLOCKED_BACKUP_REQUIRED`;
- `OUTCOME_BLOCKED_RECOVERY_REQUIRED`.

The single outcome is a primary classification. The diagnostic array retains
multiple independent failures where bounded capacity permits. Blocked plans do
not expose partial steps: `Plan::step_count()` is zero unless the outcome is
ready.

## Exact input-binding strategy

The existing `artifact::Report` and `recognition::Report` do not contain a
whole-artifact digest or another exact content identity. Passing both reports to
one function therefore does not prove that they describe the same bytes.

Preflight requires an `ArtifactBindingDecision` produced outside this module.
It must contain:

- a non-unknown verification origin;
- an authority and verification reference;
- a 256-bit identity for the proposed artifact;
- the identity bound to artifact inspection;
- the identity bound to recognition;
- an explicit verified decision.

All three identities must be valid and equal. The planner compares them but does
not compute or authenticate them. It never substitutes a filename, package
identity, family name, component name, size or recognition hint for exact
content identity.

`ContentIdentityKind` represents SHA-256 or an externally defined opaque
256-bit identity. Representation is not verification. A future streaming hash
or authenticated metadata subsystem must establish how identities are obtained
and trusted.

### Recipe-content binding

`RecipeTrustDecision` separately binds:

- exact recipe id;
- exact positive revision;
- identity of the supplied recipe content;
- identity of the independently verified recipe content;
- external authority and verification reference;
- an explicit independently verified decision.

The ids and revisions must match the supplied `recipe::Definition`, and the two
content identities must match each other. The current recipe schema has no
embedded canonical digest. Preflight therefore cannot derive the supplied
recipe identity itself and depends on a future canonical serialization and
trust-verification layer.

The optional `recipe::TrustClaim` is passed only so its structural shape can be
examined and its insufficiency made explicit. It is never promoted into a
`RecipeTrustDecision`.

## Trust verification boundary

This task implements no cryptographic verifier, certificate parser, signed
catalog, remote trust service or built-in trusted recipe registry. It validates
the completeness and consistency of an externally supplied decision; it does
not authenticate the decision's producer.

`VERIFICATION_ORIGIN_TEST_ONLY` exists so host tests can exercise successful
decision logic without pretending to supply production authority. Any such
evidence is propagated into `Plan::test_only_evidence()`.

`VERIFICATION_ORIGIN_EXTERNAL` is an integration boundary, not a verifier. The
repository currently has no production component that can truthfully populate
all required external trust and binding evidence. Production therefore remains
blocked until such components are separately implemented, reviewed and wired
under an explicit trust policy.

There is no hidden trust override, family allowlist or test bypass in the
planner.

## Artifact and recognition evaluation

Preflight checks report capacities, root/node references, candidate references,
role/evidence node references and recognition enum bounds before evaluating
requirements.

It then checks recipe artifact requirements against the concrete root node and
recognition report, including:

- format, structure and integrity;
- size bounds;
- required role and evidence level;
- exact recognition status;
- ambiguity and conflicts;
- recognised family, variant, version and hardware target where required.

Unknown identity cannot satisfy a recognised-identity requirement. Ambiguous or
conflicting identity cannot satisfy an unambiguous requirement. Corrupted,
malformed and unsupported recognition results block planning.

Component requirements are checked against direct children of the inspected
root. Names, numeric types, formats, integrity, sizes, roles and occurrence
counts are treated only as explicit predicates. Component type 100 and
`ota.bin` receive no special behavior.

## Source binding

Task 004C operations reference an artifact requirement but do not select a
concrete artifact node. Task 004D does not change that existing API. Instead,
the caller supplies bounded `SourceBinding` records for modifying operations.

A source binding identifies:

- the recipe operation index;
- the concrete artifact node;
- an optional concrete component requirement.

Root sources are checked against `[0, root.size)`. Component sources are accepted
only when the inspected node says `package_contiguous == true`; the operation's
artifact-byte range must be contained in the node's physical package range.
Logical FWSC/UFW offsets are never used as physical source offsets and never
become device destinations. Non-contiguous component layout blocks a
component-bound source rather than being inferred.

## Target and memory safety

`TargetDescriptor` is externally supplied and must provide independently
verified device identity, hardware variant, authority and provenance. Generic
namespace/key/value attributes satisfy recipe hardware requirements only when
their values are verified and meet the recipe's minimum evidence level.

The target, not the recipe, is authoritative for memory geometry and protected
regions. Preflight requires:

- complete and authoritative protection-map flags;
- bounded authoritative memory regions;
- explicit address spaces;
- non-zero, overflow-safe ranges;
- power-of-two non-zero write alignment;
- explicit writability;
- target protected regions contained in authoritative memory geometry.

For direct-write operations, preflight checks:

- destination containment in authoritative writable geometry;
- destination start and length alignment;
- overlap with every authoritative target protected region;
- overlap with earlier modifying destinations in the same address space;
- source containment;
- source/destination length equality.

OTA operations retain `ADDRESS_OTA_LOGICAL`. They are not converted into flash
addresses and are not checked against physical flash geometry. Their logical
destination ranges must still be valid and non-overlapping with earlier OTA
logical destinations.

Recipe protected regions continue to be structurally validated by Task 004C,
but they do not replace or establish the target protection map.

No actual hardware maps are built into preflight.

## Capabilities and descriptive steps

`CapabilitySet` represents available, externally verified mechanisms. It has
separate capability kinds for direct write, OTA transfer, verification and
post-install requirements. Adapter ids and verification methods must match the
recipe operation that needs them.

Successful plans contain ordered `PlannedStep` records for:

- direct-write descriptions;
- OTA transfer descriptions;
- verification requirements;
- post-install requirements.

Each record carries its recipe operation id and sequence, selected artifact and
component requirement, concrete source node, explicit source and destination
ranges, required backend or adapter, referenced earlier step where applicable,
verification method, backup/recovery prerequisites and textual post-install
requirement.

There are no function pointers, callbacks, streams, file handles, transport
objects or execution methods in a plan.

## Backup and recovery gates

AD-006 restore-first is enforced for planning in this task. A modifying plan
cannot be ready without backup evidence that includes:

- availability;
- a positive versioned-manifest version;
- verified integrity;
- verified same-device binding;
- exact target-device id match;
- externally verified provenance;
- a valid backup-content identity.

It also cannot be ready without recovery evidence that includes:

- an available recovery method;
- verified target compatibility;
- exact target-device id match;
- a prevalidated restore path;
- a recovery profile matching the recipe;
- externally verified provenance.

Tasks 004E and 004G are not implemented. The structures above represent gates
and refusal reasons only. A raw one-MiB image does not satisfy them. The
repository currently has no production backup manifest or same-device recovery
system capable of producing genuine positive evidence.

## Immutability guarantee

`Plan` stores all state privately. Public access consists only of value getters
and const pointers/references. There is no public mutable array, mutator,
executor, install-authority flag or callback. The sole friend is
`preflight::plan()`, which builds a bounded local draft and copies it into the
private result only after evaluation.

This is immutable-by-interface after a call returns. C++ does not make the
object physically immutable: callers can destroy it, assign a new default plan,
or call `preflight::plan()` again with the same object as the output destination.
Callers cannot mutate an existing plan's internals through the public API.

## Resource limits and approximate storage

All collections are fixed capacity:

- content identity: 32 bytes;
- target attributes: 8;
- memory regions: 6;
- authoritative target protected regions: 16;
- backend/adapter capabilities: 16;
- source bindings: 16;
- planned steps: 16;
- diagnostics: 32.

No heap allocation or PSRAM is required. No firmware bytes are loaded.

From the declared fields, expected storage is approximately:

- `Plan`: about 7.5 KiB;
- `TargetDescriptor`: about 1.8 KiB;
- `CapabilitySet`: about 0.8 KiB;
- backup and recovery evidence together: under 0.7 KiB;
- planner-local draft: about the same size as `Plan`;
- peak planner-local storage while recipe validation is active: roughly
  10–11 KiB, excluding caller-owned reports and definitions.

Compiler padding can change these values. Exact `sizeof` and target stack usage
must be measured during external verification.

## Diagnostics and fail-closed behavior

Diagnostics identify invalid reports and recipes, missing or mismatched content
bindings, insufficient claimed trust, recipe identity/revision/content mismatch,
unknown or ambiguous recognition, component mismatch, hardware mismatch,
missing protection maps, invalid geometry, out-of-range or unaligned
destinations, protected and destination overlap, invalid source binding, missing
capabilities, backup and recovery failures, and unsupported operations.

Malformed counts are rejected and later passes are bounded or skipped so a
malformed input cannot expand array traversal beyond fixed storage.

## Synthetic host tests

`tests/preflight_test.cpp` contains 27 deterministic tests covering the 24
required cases plus alignment, missing source binding and family neutrality.

All positive evidence, identities, device maps, recipe data and family values
are synthetic. Positive fixtures use `VERIFICATION_ORIGIN_TEST_ONLY`. The tests
do not add production recognition rules, production recipes, real hardware maps
or genuine trust/backup/recovery evidence.

Run externally from the repository root:

```sh
CXX=/usr/bin/clang++ sh tests/run_preflight_tests.sh
```

## Known production blockers

A genuine production-ready result remains blocked until separately approved
tasks provide, at minimum:

- exact artifact content identity generation and report binding;
- canonical recipe content identity generation;
- a reviewed production recipe trust verifier/resolver;
- genuine recognition evidence and trusted production recipes;
- authoritative target identity, memory geometry and protected-region data;
- reviewed backend/adapter capability registration;
- Task 004E versioned backup manifests;
- Task 004G same-device restore validation and recovery evidence;
- future executor integration and runtime verification.

This task does not begin Task 004D-UI or Task 004E.