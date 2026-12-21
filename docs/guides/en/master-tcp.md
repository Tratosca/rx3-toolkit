<!-- SPDX-License-Identifier: MPL-2.0 -->
# Master TCP

[Français](../fr/master-tcp.md) | [All guides](../README.md)

Use the RX3 stereo mix for lighting or monitoring over a direct USB-B cable. You can play ordinary tracks without preparing stems.

## Set up the drive

1. Check that the RX3 runs firmware **1.20**. In the Toolkit, select **1.20** in Modules, turn off **Samples** and turn on **Master TCP**. Both features need the same mixer output.
2. Add [Now playing](now-playing.md) if your lights also use deck position, tempo or phrases. These updates travel separately over UDP 50123.
3. Build the drive under the account you will use for playback. Load the mod and connect the rear USB-B port directly to the computer. Wait for the AlphaTheta network adapter to get a link-local address.

## Choose one receiver

- In the Windows Toolkit, open **Master TCP**, select a playback device and start the receiver. Keep the Toolkit open. Check the sample rate and the queue while playing. Stop the receiver before changing devices.
- In a custom QLC+ PEO build with the native input, choose **Auto Show > Živě > Vstup > RX3 Master TCP** instead. The Toolkit can stay closed. This input belongs to that edition of Auto Show. A standard QLC+ installation needs an audio input such as a virtual cable fed by the Toolkit.

If the connection drops, check the USB cable and close any other receiver. Discovery uses UDP 50132. The computer opens a TCP connection to port 50132 on the player. Keep firewall permissions on the USB adapter. Allow addresses in `169.254.0.0/16` if they change between connections. The log on the drive is `RX3_RUNTIME/audio-link.log`.

## Keep the pairing private

On Windows the Toolkit stores the pairing file under `%LOCALAPPDATA%\XDJ-RX3 Toolkit\audio-link\pair`. The USB image contains a copy. Anyone with the image can use that pairing. The audio and pairing handshake are unencrypted. Use a private, direct link. Keep both files out of shared folders and bug reports.
