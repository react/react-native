# Independent binary props integrations

These unstable APIs connect a C++ Props writer to an Android ViewManager in the
same React Native build. Ship both halves together. A descriptor is part of the
component's implementation, not a version-independent interchange schema.

## Opt in and dispatch

Implement `Props::getBinaryDiffProps` in C++ and explicitly override
`ViewManager.experimental_supportsBinaryProps()` to return true. A delegate-less
manager can implement `experimental_setPropFromBinary` for independent setters.
`BinaryPropReader.applyBaseProp(manager, view)` invokes ordinary base View
setters. Direct component ids must be dense starting at 512: the C++ schema
loader stops at the first missing name. Raw id 0 is separate from this
enumeration. Component id 600 alone does not register fallback metadata. Unknown
records can be skipped using their outer lengths.

A wrapper that applies custom props, refreshes state-derived props, then applies
base props must override the outer `experimental_updatePropertiesFromBinary`
hook instead. Use `BinaryPropReader.forEach(buffer, start, end, action)` to walk
the update, dispatch custom values through the same closures used by the map
path, refresh state-derived props, apply unowned base records, and call
`onAfterUpdateTransaction` exactly once. Override both overloads when the
wrapper also handles genuine map overrides. Base names owned by the wrapper must
go through its custom closure rather than being applied twice. C++
`viewPropId(name)` identifies names handled by View Props.

Runtime-named props, as used by Expo wrappers, can occupy one named Mixed map in
the Raw section: `beginRaw(0)`, write a tagged map with a section-local id, then
`end(section)`. The Java reader uses `records()` followed by `readMap()` and
`getDynamic(name)`. Section-local numeric ids are not a replacement for runtime
prop names. Raw content has no generic semantic replay; its owner must implement
that if it needs replay. A manager that has not opted in still receives the map
update hook and recognized base props. It cannot recover private Raw content.
Sending that content without the matching Java opt-in is an integration error.

## Structs and ownership

A `BinaryStructDescriptor` declares fields in spec order, including optionality
and explicit enum, nullable, union and nested-array layouts. Field ids preserve
the legacy field-id encoding; compact presence bits use descriptor ordinals, not
ids. Use the same order and union-arm order in C++ and Java. Both point and
percent arms may store a float: select the arm explicitly with `binaryUnionArm`,
or use the `ValueUnit` writer overload. Equal storage widths do not select an
arm.

The C++ compact sink writes a presence mask followed by present field bodies. A
missing call means absent; a null call writes the declared null arm. Nullable
array elements use the same explicit null union selector. An empty non-null
struct has a zero-length body and remains distinct from null. Mixed maps remain
named tagged maps, and can contain heterogeneous arrays and values.

`reader.readMap(layout)` and `reader.readArray(elementDescriptor)` validate and
copy exactly the root prop span before invoking a setter. These lazy values and
their children may be retained after the update, JNI array reuse, or unmount.
Children, Dynamics and entry values share that owned array. Construction creates
no offset index or materialized collection. `toHashMap` and `toArrayList`
explicitly return fresh deep collections. Typed tagged arrays use tag 7 with
tagged children; a typed struct array uses tag 12. Untyped `readMap()` and
`readArray()` read named tagged data.

A `BinaryPropReader`, its `buffer`, and Raw offsets are borrowed for the
synchronous callback. Do not retain them. Copy any private Raw span that a
setter retains. `fields()` traverses legacy tag-9 fields or tag-7 elements, not
compact bodies. A known compact value requires its matching descriptor;
malformed framing, missing required fields, invalid selectors and enum indices
are decode errors.

Primitive getters throw for null or the wrong type. Missing map keys throw from
`getType` and `isNull`; nullable reference getters return null for missing or
null. Readable maps/arrays compare structurally across Java-only, native and
binary implementations. Numbers use JavaScript Double comparison, canonical NaN
and distinct signed zero. Ordinary Java collections and third-party readable
classes do not gain new symmetric equality guarantees.

## State and tests

Binary mounting passes a sentinel `ReactStylesDiffMap` to `updateState`, rather
than a materialized copy of the binary props. Retain the state derived by
setters and compose it with the supplied StateWrapper. A wrapper that ignores
the props argument on its map path should do the same on its binary path.
Props-only updates still refresh state-derived props; state-only updates still
compose with the retained custom props. A nullable StateWrapper and genuine map
overrides retain their normal meaning.

`BinaryPropsLibraryManagerTest` exercises simple View and ViewGroup wrappers,
runtime Mixed props, retained compact values, map/binary transitions, state-only
and props-only updates, base-name ownership and one transaction callback.
`BinaryPropsMountingTest` exercises the outer wrapper through preallocation,
creation, props/state updates and state lifetime, including the actual sentinel.
Shared C++/Java wire fixtures pin field and arm order independently of either
decoder.
