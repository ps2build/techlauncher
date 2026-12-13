# Code style

The owner's code style guide, copied from their style rules so that it is available without other tools. Only section 5 is changed: it points to the C++ and C sections below. techwritescode asked for it to be applied at every step of the launcher work (PS2-264 c589). Check every change against the checklist in section 9.

How the guide maps to this repository:

| Topic | In techlauncher |
|---|---|
| Project intent (section 1) | Defined project |
| Core library (C++ section) | The repository has no own core library. It uses the standard library spellings: `std::unique_ptr`, `std::make_unique`, `std::array`, `std::span`, `std::string_view`. Exceptions and RTTI are off (`-fno-exceptions -fno-rtti`). |
| Modules (C++ section) | ps2build has no C++20 module support. One header and one source per concept, `#pragma once`. |
| Layers (C++ section) | `Core`, `Platform`, `Gs`, `Storage`, `Launch`, `Motion`, `Ui`, `Assets`; see [architecture.md](architecture.md). |
| Formatter | `.clang-format` in the repository root wins over this guide. |
| Repository-specific rules | [conventions.md](conventions.md) |

## Engineering rules

The rules state a reason. When a case is not covered, apply the reason.

When a rule conflicts with the repository's formatter config, linter config, `CONTRIBUTING` file or the conventions of the file being edited, the repository wins. When a rule conflicts with a strong idiom of the language, the language reference file (§5) states which one wins.

### 1. Project intent

Decide the intent before writing code. If it is not obvious, state it in one line.

| | Experiment | Defined project |
|---|---|---|
| Goal | Works | Optimized, understood, maintainable |
| Priority | works > small > readable | understood > explicit lifetimes > fast > small > convenient |
| Dependencies | whatever is fastest | own the primitives that matter; libraries only for the domain itself |
| Structure | single file, globals permitted, region sections | layered modules, hidden state, handles, interfaces |
| Errors | print or crash | every failure path classified (§2.3) |
| Comments | almost none | contracts, units, invariants |

- Indicators of a defined project: formatter config, CI, design documents, `CONTRIBUTING`, module or package hierarchy.
- Code in a defined project can be experiment-grade if its scope is small. Mark it with a specific `TODO:` comment that states the completed form.
- Ask only when the intent is unclear and the choice is expensive to reverse.

### 2. Principles

#### 2.1 Understand everything that runs
**Reason:** code that cannot be stepped through or reasoned about from source cannot be optimized or debugged.
- A facility with no hidden behavior (views, spans, intrinsics, plain data types) is permitted.
- A facility that hides allocation, type erasure, control flow or global state needs a reason. Examples: reflection-based dependency injection, aspect proxies, ORM lazy loading, annotation or decorator magic, code generators whose output nobody reads.
- Native languages (C, C++, Rust): in a defined project, own the containers and pointers where the standard library hides behavior. The language reference states the details.
- Managed languages (Go, Java, C#, TypeScript): the standard library is permitted. Add a framework only if the repository already uses it or the domain requires it.
- Add debugger visualizers for new containers and handles where the toolchain supports them.

#### 2.2 Make state and lifetime visible
**Reason:** a reader must be able to tell from the type who owns a resource and when it is released.
- Reference resources across subsystem boundaries with handles (typed IDs), not pointers or object references.
- Pair every acquire with a release: Create/Destroy, Open/Close, `defer`, `using`, try-with-resources. Put the release directly after the acquire if the language permits.
- An owner cannot be copied. Shared ownership requires a reason.
- Keep mutable global state private to its file or package, behind a narrow API. Separate the write side (event feed) from the read side (queries).
- Every background task (thread, goroutine, timer, listener, subscription) has one owner and a stop path.

#### 2.3 Failure is information
**Reason:** a silent failure costs more time than a crash.
- Recoverable: log or wrap with a subsystem tag, and return a falsy value, an error value or a result type.
- Unrecoverable: log with the value that explains the failure, include a stack trace if the platform gives one, and stop.
- Do not use exceptions for control flow. In languages where exceptions are the idiom (Java, C#, TypeScript), use them for failures only.
- Never swallow a failure. An empty catch or an ignored error value requires a comment that states the reason.
- Decide per call site: if the caller can do something useful, the failure is recoverable.

#### 2.4 Build what the current goal needs
**Reason:** speculative abstraction has cost and no return.
- Add an interface only when a second implementation exists or is planned. A test double is a second implementation only if the test cannot use the real one.
- Write a specific `TODO:` comment instead of a partial generalization.
- Remove any parameter, layer, option or configuration key added "in case".

#### 2.5 Use the medium's own idiom
**Reason:** consistency is in the method, not the surface.
- Each language has its own naming, formatter and error idiom. Read the language reference (§5) before writing code in that language.
- Commit the formatter and linter config. Never format against it.
- If unsure, copy the nearest existing code in the repository.

#### 2.6 Mirror the data
**Reason:** code that mirrors a layout can be verified by inspection.
- Write binary formats as field-for-field structs or records with fixed-width types.
- Give size and offset arithmetic a one-line layout comment.
- Make byte order explicit at every read and write.
- Validate external data once, at the boundary, and convert it to an internal type. Inner code trusts the internal type.

#### 2.7 Do or orchestrate
**Reason:** a function that mixes levels forces the reader to hold all levels at once.
- A function either does one concrete operation or orchestrates other functions. Not both.
- An orchestrator reads as the outline of the operation. It contains no platform calls and no inline arithmetic.
- If a step can be summarized as a phrase ("read the file", "compute delta time"), make it a function.
- Do not split below a meaningful operation. A one-line function used once is noise.

#### 2.8 Platform specifics behind named utils
**Reason:** platform, SDK and vendor APIs leak types and hide intent.
- Put OS, SDK, cloud and vendor calls in util functions or wrapper modules named for the operation, not the API: `ReadFileBytes`, not `CreateFileA` at the call site; `uploadReport`, not an S3 client call in a request handler.
- Express mappings as data where possible: a lookup table, not a long `switch`.
- Event sources only dispatch. They translate the platform event and call one function.
- Platform and vendor types never leave the wrapper.

#### 2.9 Comments
**Reason:** comments that restate code become wrong. Comments that state what code cannot express save time.
- Use line comments (`//` or `#`). Comment rarely (about one per 150 lines).
- Comment only: the reason for a non-obvious choice, a contract, units and conventions, a coupled invariant, a specific `TODO:`.
- Do not narrate code. Do not write banners or author headers.
- Doc-comment blocks only where the language toolchain consumes them for a published API (Javadoc, XML docs, TSDoc, rustdoc, Go doc). Keep them short. The language reference states the rule.
- Put parameter names in backticks.
- Write comments in STE100 (§7).

#### 2.10 Vertical spacing
**Reason:** blank lines show the structure of a function. A reader sees the steps before reading the statements.
- Divide each function body into paragraphs. One paragraph is one logical step. Put one blank line between paragraphs.
- Put each phase in its own paragraph, also if the phase is one line: begin, the work, end.
- Keep a declaration with the statement that fills it.
- Keep a group of field assignments in one paragraph.
- Put a guard at the start of a function in its own paragraph.
- Put a blank line before and after a braced `if`, `for` or `while` block. Exception: a check of the statement directly above it stays attached (Go `if err != nil` is always attached).
- Keep a `return` with the paragraph that calculates its value. Put a standalone success return in its own paragraph.
- Group class or struct members by purpose, with one blank line between groups.
- Use one blank line maximum inside a function.

### 3. Uncovered cases

1. Copy the nearest existing code in the repository.
2. If there is none, use the option that a reader can understand and debug from source alone.
3. If both options are equal, use the smaller option.
4. State the choice in one line.

Do not ask about matters of taste.

### 4. Examples

**Orchestrator over doers, platform behind utils, vertical spacing (Go):**
```go
func (a *App) Run(ctx context.Context) error {
	if err := a.load(ctx); err != nil {
		return fmt.Errorf("app: load: %w", err)
	}

	ticker := time.NewTicker(a.frameInterval)
	defer ticker.Stop()

	for {
		select {
		case <-ctx.Done():
			return nil
		case <-ticker.C:
			a.update()
			a.render()
		}
	}
}
```
Not: file reads, timing arithmetic and output writes inline in the loop.

**Handle (TypeScript):**
```ts
// The value 0 is not a valid ID. The store sets the ID to the slot index plus 1.
export type TextureId = number & { readonly __brand: "TextureId" };
```
Not: texture objects passed between subsystems.

The language references contain more examples.

### 5. Language references

Read the section for the language in use before writing code: [C++](#c-conventions) for the EE code in `src/` and `hosttest/`, [C](#c-conventions-1) for the IOP module in `iop/monitor/`. References for other languages are not copied; they do not apply to this repository.

### 6. API accuracy

If a library, engine or framework API may not exist, check the source or the documentation, or say that it is not verified. Do not invent it.

### 7. Documentation and comment language: ASD-STE100

Write all comments, READMEs, design documents and user documentation in ASD-STE100 Simplified Technical English. Code identifiers are technical names and are permitted.

#### Words
- Use only approved words, with their approved meaning. Use one word for one meaning, and the same word for the same thing every time.
- Substitutions: `make sure` (not ensure, verify), `use` (not utilize, leverage), `release` (not free, in prose), `is not valid` (not invalid), `before`/`after` (not prior to, following), `start`/`stop` (not initiate, terminate), `show` (not display, indicate), `because` (not due to, since), `if` (not in case, assuming).
- Do not use phrasal verbs, `-ing` forms as verbs or modifiers, or noun clusters of more than three words.
- Do not use hedges or filler (basically, simply, just, robust, powerful).

#### Sentences
- Procedural sentences: 20 words maximum. Descriptive sentences: 25 words maximum. Paragraphs: 6 sentences maximum, one topic each.
- Use the active voice and simple tenses (present, past, future).
- Write full sentences. Do not omit articles, verbs or `that`: `The value 0 is not a valid ID.`, not `0 = invalid`.
- Write instructions as commands, one instruction per sentence. Put conditions first: `If the slot is empty, add it to the free list.`
- Use vertical lists for sequences and sets of conditions.
- Start warnings and cautions with a command: `Do not use the handle after DestroyTexture.`

#### Documents
- One canonical document per subject. State this at the top and link related documents (roadmap, open questions, decision log).
- Keep decided items and open items separate. State a decided rule plainly. Write a missing value as `This value is not decided. See OpenQuestions.md #N.` Do not guess.
- Each dated decision log entry states what was decided, which section changed, and which code the decision unblocks. Remove the entry after the code is complete.
- Structure reference sections as: purpose, rules, limits, procedure.

#### Example
```markdown
## Texture handles

Each texture has a `TextureHandle`. The handle contains a 32-bit slot ID.
Only the render backend owns the GPU texture objects. All other code keeps handles only.

### Rules

- An ID of 0 is not valid. A handle that has the default value is not valid.
- The backend sets the ID to the slot index plus 1.
- `DestroyTexture` releases the slot. Then `CreateTexture` can use that slot again.

### Limits

The system does not find a handle that you use after `DestroyTexture`.
If this causes problems, add a generation counter to the ID.

### Procedure: release a texture

1. Make sure that the handle is valid.
2. Call `DestroyTexture` with the handle.
3. Do not use the handle after this step.
```

### 8. Commits and pull requests

- Subject only. Imperative, 2–6 words, no prefix, no trailing period: `Add Font class`, `Fix inconsistent paths`.
- One topic per commit. Name branches by intent: `windows-fix`.
- Never write multi-clause messages ("Introduce X, refactor Y, and enhance Z").
- If the repository has a `CONTRIBUTING` file or a commit convention, follow it. Do not write PR descriptions, issues or release notes unless the user asks.

### 9. Checklist

1. Is the project intent stated or clear, and does the code match it?
2. Can a reader tell who owns each resource and when it is released?
3. Is each failure path recoverable and logged or wrapped, or fatal with context?
4. Is anything added "in case"? Remove it.
5. Does each function only do one operation or only orchestrate?
6. Is every OS, SDK and vendor call inside a named util or wrapper?
7. Does the code match its language reference and repository (formatter, linter, nearest code)?
8. Do comments state only reasons, contracts, units, invariants or a specific TODO?
9. Are comments and documents in STE100?
10. Is the commit subject in the correct form?
11. Does each function body divide into paragraphs, one per step, with phases separated?

## C++ conventions

These rules apply to C++20 and later. They come from engine code with a custom core library. If the repository uses the standard library as its core, keep all rules except "Core library" and use the standard spellings.

### Hidden behavior (§2.1)

- Defined projects with their own core library: no STL in project code. Use the project's own containers and pointers. The C runtime is permitted. Use `std::` only where the language requires it (`std::initializer_list`).
- A facility with no hidden behavior (view types, intrinsics) is permitted. A facility that hides allocation, type erasure or global state (`std::function`, iostreams, exceptions) is not.
- Add natvis (or the equivalent for the debugger in use) for new containers and handles.

### Structure

- One module partition per concept: `export module Core:Array;`. Aggregate in `Module.cppm` with sorted `export import :X;`.
- If the repository uses headers, one header and one source file per concept, with `#pragma once`.
- Use the global module fragment only for C and platform headers. Use `<cxxx>` headers (`<cstring>`, not `<string.h>`).
- Layers: `Core` → `System` → application. A layer never imports a higher layer.

### Core library

If the repository has its own core library, use its spellings. Example from one engine:
- `Array<T>`: `Add`, `Emplace`, `Reserve`, `Resize`, `Clear`, `RemoveAt`, `Back`, `PopBack`, `Size`, `IsEmpty`.
- `FixedArray<T, N>`: `Data`, `Size`. `Bitset<N>`: `Reset`.
- `String`: `Data`, `Size`, `IsEmpty`, `String::Format`.
- `UniquePtr`/`MakeUnique`, `SharedPtr`/`MakeShared`, `Internal::Move`, `Internal::Forward`.
- Use `IsEmpty()`, not size comparisons. Never mix in STL spellings.

### Naming

| Element | Form | Example |
|---|---|---|
| Types, functions, methods, namespaces, local lambdas | `PascalCase` | `CreateBuffer`, `FlushPending` |
| Private members | `_camelCase` | `_textureFreeList` |
| Public struct fields | `PascalCase` | `Id`, `PerInstance` |
| Locals, parameters | `camelCase` | `newCapacity` |
| Constants, enum values | `SCREAMING_SNAKE`; format names as the format spells them | `SSO_CAPACITY`, `BufferUsage::VERTEX`, `R8_UNORM` |
| Interfaces implemented by client code | `I` prefix | `IGame` |
| Platform abstractions | `XBackend`; implementations named by API | `RenderBackend`, `D3D11Backend` |

### Types and idioms

- Use fixed-width aliases (`u8 u16 u32 u64 i8 i16 i32 i64 f32 f64 usize`) everywhere, including signatures. If the repository has none, use `<cstdint>` types.
- `enum class`; underlying type when size matters; trailing `COUNT` when used as an index.
- `static_cast` and `reinterpret_cast` only. `auto` only for lambdas and obvious types.
- `const` by-value parameters and unchanged locals. `[[nodiscard]]` on queries. `noexcept` moves. `final` concrete backends. `override` always. `nullptr`. No `this->`. Postfix `i++` in loops.
- Placement new: `new(slot) T(Forward<Args>(args)...)`. Container storage: `operator new(sizeof(T) * n)` with an `if constexpr` trivially-copyable fast path.
- Assignment operators: `if (this != &other) { … } return *this;`.

### Errors (§2.3)

- Recoverable: `Debug::Log("D3D11: Failed to create texture"); return TextureHandle{};`
- Unrecoverable: `Debug::LogFatal("D3D11: Failed to read shader", path);` (log, stack trace, stop).
- No exceptions.

### Handles and descriptions

- Handle: `struct XHandle { u32 Id = 0; explicit operator bool() const; }`. 0 is not valid. Store `index + 1`. Reuse slots with a free list.
- Destroy validates: `if (!handle || handle.Id > _items.Size()) return;`.
- Creation parameters go in `XDesc` structs with default values and static presets (`DepthStencilState::Default()`).

```cpp
export struct TextureHandle
{
    // The value 0 is not a valid ID. The backend sets the ID to the slot index plus 1.
    u32 Id = 0;
    explicit operator bool() const { return Id != 0; }
};
```

### Class layout

- `public` → private methods → separate `private:` block of members with in-class initializers.
- Single-statement bodies on one line: `~String() { Release(); }`.
- `explicit` single-argument constructors. Polymorphic bases: `virtual ~Base() = default;`, pure virtuals, no data.
- Free functions instead of classes when there is no state.

### Format

- LLVM base, Allman braces everywhere, 4-space indent, 120 columns, `PointerAlignment: Left`, indented namespaces.
- One-line form only for guards (`if (x) return;`) and single-statement accessors. Never a brace-less body on the next line.

### Diagnostics

- The log function is variadic and uses `ToString()` members or free `ToString` overloads. Give loggable types a `ToString()`.
- Start messages with the subsystem tag: `"D3D11: …"`.

### Immediate-mode UI

- Widgets are free functions: `Widget(UiContext&, UiId, Rect, …)`. Return `true` on interaction.
- Hot, active, focus and per-id state live in `UiContext`. Drawing goes to layer draw lists.

### Examples

**Vertical spacing:**
```cpp
void Reallocate(usize newCapacity)
{
    T* newData = AllocStorage(newCapacity);

    if constexpr (IsTriviallyCopyable<T>)
    {
        memcpy(newData, _data, sizeof(T) * _size);
    }
    else
    {
        for (usize i = 0; i < _size; i++)
        {
            new(newData + i) T(Move(_data[i]));
            _data[i].~T();
        }
    }

    FreeStorage(_data);
    _data = newData;
    _capacity = newCapacity;
}
```

**Orchestrator over doers:**
```cpp
Texture(const SharedPtr<Application>& app, const String& path)
{
    _renderer = app->GetRenderer();
    const Array<u8> fileData = ReadFileBytes(path);

    i32 width = 0, height = 0, channels = 0;
    u8* pixels = Image::Load(fileData.Data(), fileData.Size(), &width, &height, &channels, 4);
    if (!pixels)
    {
        Debug::LogFatal("Texture: Failed to load", path);
        return;
    }

    _width = width;
    _height = height;
    _handle = _renderer->CreateTexture(pixels, width, height, TextureFormat::RGBA8_UNORM);
    Image::Free(pixels);
}
```
Not: one constructor with `CreateFileA`, `ReadFile`, the image decoder and the GPU upload inline.

## C conventions

### Language and naming

- C99 or C11. Use the version that the repository uses.
- `snake_case` for functions, variables and struct tags. Prefix each public function with the module name: `pak_read_header`.
- `SCREAMING_SNAKE` for macros and enum values.
- Use `struct` tags. Do not typedef struct names. Typedef function pointer types only.
- Win32 programs use Win32 naming (`PascalCase`, Hungarian parameters where the API uses them).

### Types and idioms

- `<stdint.h>` types for data on disk, on the wire and in hardware registers. `size_t` for sizes and counts.
- `const` on locals that do not change and on pointer parameters that are read only.
- Initialize with `= {0}`.
- `static` on every function and global that is not part of the module API.
- Predicates return `int` 0 or 1. Put a short comment on each failing branch.

### Lifetime (§2.2)

- Pair each `x_create` or `x_open` with `x_destroy` or `x_close`.
- In a function with more than one resource, release with a single cleanup label (`goto cleanup;`) in reverse order of acquisition.
- The comment on each public function states who owns the returned memory.

### Errors (§2.3)

- Recoverable: print to `stderr` with a module tag and return a negative value, 0 or `NULL`.
- Unrecoverable: print the value that explains the failure and call `exit(1)` or `abort()`.
- Check every return value of the C runtime and the OS.

### Binary data (§2.6)

- Mirror the format field for field in a struct with fixed-width types.
- Do not cast a byte buffer to a struct pointer if alignment or byte order can differ. Read each field with an explicit byte-order function.

### Small tools

- One file. Sections with `// region Name` and `// endregion`.
- A `print_help` function with a usage line.
- `main` is an orchestrator: parse arguments, do the work, report.

### Format

- Allman braces, 4-space indent, 120 columns. Use the repository's `.clang-format` if it exists.
