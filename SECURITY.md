# Security Policy

## Supported versions

Only the latest released version receives security fixes.

## Reporting a vulnerability

Please do not open a public issue for a suspected security vulnerability.

Report vulnerabilities privately to the maintainers through the repository's GitHub Security Advisories (once the repository is hosted on GitHub). Include:

- A description of the issue and affected component
- Steps to reproduce or a proof of concept
- The platform and version
- Any suggested mitigation

We will acknowledge receipt and work on a fix. Because this project handles untrusted document files, reports involving file parsing, container handling, decompression, image/font decoding, or the FFI boundary are treated as high priority.

## Scope notes

- The apps and Launcher have no network access by design. Reports that assume network reachability from these components are out of scope unless they demonstrate a local code path.
- The Installer is the only component with network access, and only to GitHub Releases when started by the user.
