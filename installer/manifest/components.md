# TowelOffice Installer Components

This manifest defines the logical components the installer manages.

## Components

- `core` (required, locked): Rust FFI runtime libraries and shared resources.
- `launcher` (required, locked): TowelOffice Launcher control center.
- `database` (optional): Database app.
- `writer` (optional): Word Processor app.
- `spreadsheet` (optional): Spreadsheet app.
- `slideshow` (optional): Slideshow app.
- `desktop-publishing` (optional): Desktop Publishing app.
- `vector` (optional): Vector Image Editor app.

## Rules

- Core and Launcher are always installed.
- The installer is the only component that may use the network, and only when the user starts it.
- Downloads come only from the project's GitHub Releases.
- Every downloaded artifact is verified against the signed checksum manifest and SHA-256 hash before installation.
- Install is staged, verified, then committed. Failures roll back using the install manifest.
