# Third-party notices

## JUCE

This project fetches JUCE 8.0.17-security at commit
`dabd5ad13cd869cba41046947fffc8e5ce5cd662` during its first native build.
JUCE source is not included in this source archive.

JUCE modules are dual-licensed under the GNU Affero General Public License v3
and the JUCE commercial licence. Project-specific source does not change the
licensing requirements of JUCE or its dependencies. A suitable JUCE licence may
be required for the intended distribution.

- Licence and dependency inventory for the pinned version:
  https://github.com/juce-framework/JUCE/blob/8.0.17-security/LICENSE.md
- JUCE 8 licence terms: https://juce.com/legal/juce-8-licence/
- AGPLv3: https://www.gnu.org/licenses/agpl-3.0.html

The pinned JUCE tree includes the Steinberg VST3 SDK under its MIT licence and
Apple AudioUnitSDK under Apache 2.0. It also includes third-party font, Unicode,
image, and audio-codec libraries. Their respective notices remain in the fetched
JUCE tree; consult its LICENSE.md when preparing a binary redistribution.

VST is a trademark of Steinberg Media Technologies GmbH. Audio Units and macOS
are Apple technologies. Product format compatibility does not imply endorsement.

## Project assets

The user interface is drawn in code. It contains no downloaded artwork, font
files, cabinet impulse responses, or commercial amplifier profiles. System fonts
are used. Demo audio is synthesized by `tests/render_demo.cpp`; it contains no
third-party recording or copyrighted performance.

## Verification tools

Any plugin validator or development tool used while checking this project is
not bundled as part of the plug-in. The recorded test results identify the tool
and platform used.
