# Building MidiSyncTool

[SynthLib](https://github.com/chrispurusha/SynthLib) must be checked out beside this folder; its [build notes](https://github.com/chrispurusha/SynthLib/blob/main/Docs/build.md) say what it needs. The VST3 needs the VST3 SDK too, at
`~/Documents/vst3sdk` or `$VST3_SDK`.

    ./do-plugin                     both formats, installed; or ./do-plugin au for the Audio Unit alone
    ./do-uncrustify                 after any edit
    ./do-release beta               the .dmg and the Linux .tar.gz, on the Desktop

## Releases

Builds a universal (arm64 + x86_64) plug-in, ad-hoc signs it, and writes a `.dmg` containing it and
a `Read Me First.txt` to the Desktop, ready to attach to a GitHub release. It never installs over
the copy the machine is running, and it never creates or pushes the tag — it prints the `git tag`
commands to run once the `.dmg` has been checked. It then runs `./do-release-linux` at the same version, which writes
`MidiSyncTool-<version>-linux.tar.gz`: the VST3 for x86_64 and aarch64 Linux, experimental (`MST_RELEASE_SKIP_LINUX=1`
leaves it out).

Versions are semver git tags of the form `V<major>.<minor>.<patch>-beta.<n>`. The `.dmg` is built
before the tag exists, so the script computes the next version from the newest tag: `beta` is the
everyday one, with `patch`, `minor`, `major` and `final` for the rest. An explicit version
(`./do-release 0.9.0-rc1`) is used as given — which is how the first release had to be named, since
the repository had no tags at all.

There is no paid Apple Developer membership behind this project, so releases cannot be notarized.
A host will silently refuse to list the plug-in until the quarantine flag is cleared, and those
instructions ship inside the `.dmg`.
