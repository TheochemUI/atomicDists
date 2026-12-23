# Security Policy

## Reporting a vulnerability

Email the maintainer at [rgoswami@ieee.org](mailto:rgoswami@ieee.org) with a
description, a way to reproduce the problem, the affected version or commit, and
the expected impact. Do not open a public issue for security matters.

## Supported versions

Security fixes land on `main` and ship in the next `vX.Y.Z` tag. Upgrade to the
latest tag before reporting.

## Scope

In scope: the program `atmdist`, also when it reads untrusted `con` files, and
the headers.

Out of scope: defects of readcon-core, minimage, Arrow or range-v3 themselves,
which belong to those projects.
