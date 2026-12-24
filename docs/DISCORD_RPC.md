# Discord Rich Presence

God of War and God of War II can show Rich Presence while running. The integration is an opt-in PC feature and does
not affect the games when it is not configured.

## Set up the Discord application

1. Create an application in the [Discord Developer Portal](https://discord.com/developers/applications).
2. Copy the application's **Application ID** into `GOWC_DISCORD_CLIENT_ID` in
   [`src/platform/discord_rpc.cpp`](../src/platform/discord_rpc.cpp), replacing the empty string.
3. Start the Discord desktop client, then launch either game.

The game's large image uses its matching public PNG URL directly; uploading image assets in the Developer Portal is
not needed. The activity is **Playing God of War** or **Playing God of War II**. It retries the local Discord IPC
connection if Discord is not running yet, and clears the activity when the game exits. Rich Presence remains disabled
while `GOWC_DISCORD_CLIENT_ID` is empty. The activity also has a **Github** button linking to the project; Discord
shows its popout icon for the external URL.
