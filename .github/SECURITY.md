# Reporting a Floki vulnerability

Floki is in pre-release. Include the exact commit you tested. The current development branch is [main](https://github.com/nakafaai/floki/tree/main).

## Contact the maintainers privately

Email [contact@nakafa.com](mailto:contact@nakafa.com) with the subject `Floki security`. Start with a brief description of the affected component and impact. Ask for a private transfer method before sending a sensitive file. Keep technical details out of public issues, discussions and pull requests while the report is being assessed.

These details help us reproduce the problem.

- The commit, Blood version, host OS and, for device issues, the backend and driver.
- The smallest steps that reproduce the problem on a system you control.
- What you expected, what happened and which files, processes or data could be affected.
- A short, redacted diagnostic or a synthetic scene that you have permission to share.

Remove credentials, account identifiers, personal paths, private footage and licensed SDK files. Avoid testing against other people's machines, accounts or game sessions.

## Coordinating a fix

Maintainers can use the reproduction to confirm the affected versions, prepare a fix and add a regression test. Please coordinate the timing of public disclosure with them. If a problem concerns behavior in the community, use the [code of conduct](../CODE_OF_CONDUCT.md).
