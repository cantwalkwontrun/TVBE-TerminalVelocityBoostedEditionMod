# Reporting a security issue in TVBE

Use [GitHub’s private reporting form](https://github.com/cantwalkwontrun/TVBE-Terminal-Velocity-Boosted-Edition-Mod/security/advisories/new) for suspected vulnerabilities in the DLL, save handling, build scripts or release package. Keep sensitive details out of public issues.

Include the TVBE release or commit, Steam build, Windows version and a short explanation of the impact. Describe what you expected and what happened. If relevant, include the SHA-256 of the archive you downloaded. Redact usernames, paths and account identifiers. Please leave out personal saves, credentials and game binaries.

For ordinary bugs such as a missing controller binding or a display mode that fails to apply, use [GitHub Issues](https://github.com/cantwalkwontrun/TVBE-Terminal-Velocity-Boosted-Edition-Mod/issues).

## Checking a download

Download the ZIP from [TVBE releases](https://github.com/cantwalkwontrun/TVBE-Terminal-Velocity-Boosted-Edition-Mod/releases). In PowerShell, open the folder containing the archive and run the command below, substituting your version.

```powershell
Get-FileHash -Algorithm SHA256 -LiteralPath .\TVBE-1.0.1.zip
```

Compare the result with the ZIP digest on the release page. If they differ, leave the archive unopened and report the discrepancy privately. Install the DLL only in the supported game's folder. Keep a separate copy of your saves.
