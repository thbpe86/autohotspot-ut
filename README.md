# Auto Hotspot for Ubuntu Touch

Auto Hotspot turns on your phone's Wi‑Fi hotspot when one of your chosen Bluetooth devices connects, such as a car stereo, headphones or a laptop. When none of them has been connected for a set time (60 seconds by default), it turns the hotspot off again.

Requires Ubuntu Touch 24.04.

## Installation

### Download from Releases

Download the `.click` file (arm64) from the [Releases](https://github.com/thbpe86/autohotspot-ut/releases) page, copy it to the phone and run this in a terminal on the phone:

```sh
sudo click install --user=phablet --allow-unauthenticated autohotspot.thbpe86_*_arm64.click
```

The app is unconfined: it has to run in the background and switch the hotspot, which a confined app can't do. The installer warns that the package isn't signed. That's expected.

### Build it yourself with Clickable

You need [Clickable](https://clickable-ut.dev) 8.4 or newer and a phone in Developer Mode (**System Settings › About › Developer Mode**) connected over USB.

```sh
git clone https://github.com/thbpe86/autohotspot-ut.git
cd autohotspot-ut
clickable
```

This builds the app, installs it on the phone and starts it.

## How to use it

1. **Set up the hotspot once.** In **System Settings › Hotspot**, choose a network name and password, then switch the hotspot off again.
2. **Pair your device.** In **System Settings › Bluetooth**, pair the car stereo, headphones or other device you want to use as the trigger.
3. **Open Auto Hotspot** and tick that device under **Trigger devices**. You can tick more than one.
4. **Switch on Automatic hotspot.** The status changes to "Running in the background". You can close the app now; it keeps working, and it starts again after a reboot.

From then on:

- When a ticked device connects, the hotspot turns on within a few seconds.
- When the last ticked device disconnects, the hotspot turns off after the delay you set under **Switch off after (seconds)**. If a device reconnects before then, the hotspot stays on.
- With **Leave a hotspot I turned on myself** switched on (the default), the app never turns off a hotspot you switched on by hand.

Good to know:

- While the hotspot is on, the phone isn't connected to other Wi‑Fi networks. It rejoins your usual network about a minute after the hotspot turns off.
- Sometimes the phone can't start the hotspot straight away. The app tries again every 20 seconds, up to three times.

## Uninstalling

First switch **Automatic hotspot** off in the app, so the background service is removed. Then uninstall the app as usual.
