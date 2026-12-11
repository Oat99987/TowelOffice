# ADR 0002: FFI safety rules

- Status: Accepted
- Date: 2026-12-11

## Context

The C++ UI must call into the Rust core. FFI is inherently unsafe.

## Decision

- Only `crates/ffi` may use `unsafe`.
- Every `unsafe` block must have a safety comment explaining invariants.
- All exported functions catch panics (`catch_unwind`) and return error codes.
- Errors are stored thread-locally; callers retrieve them with `towel_last_error_message()`.
- Handles are opaque pointers allocated by Rust and freed only by matching `*_free` functions.
- Strings returned by Rust are freed with `towel_string_free()`.
- No Rust types cross the boundary; only C types and opaque handles.

## Consequences

- A Rust panic cannot unwind across the C ABI.
- The C++ side has a small, auditable surface.
