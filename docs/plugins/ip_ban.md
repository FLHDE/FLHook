# IP Ban

<!-- description of ip_ban -->
Bans players by their IP address, or by the login ID that Freelancer keeps in the registry of their computer. Can also limit how many can join from the same address.
<!-- end -->

FLHook can ban accounts itself, but players can simply create a new one. This plugin finds them by other means:

- **Banned IPs** are addresses. `203.0.113.*` stands for all addresses that start with this. Such a range often has other players too, who then can't join either.
- **Banned login IDs** belong to an installation of the game. They only work together with DS Account Manager, which writes the files `login_*.ini` with these IDs to the folders of the accounts.

If this hits someone who has done nothing, let their account in with `.authchar <player>`, or add it to **Allowed accounts**.

Players are checked when they dock or undock for the first time after joining. They see the **Ban message**, and are kicked some seconds later.

With **Connections per IP**, only that many players can be online from the same address. It doesn't apply to superadmins and **Allowed accounts**. Players who live together have the same address, so don't set it to 1 without a reason. The idea comes from [Freelancer: Sirius Revival](https://github.com/Freelancer-Sirius-Revival/FLSR).

If you change the file yourself, `.reloadbans` reads it again.

FLHook itself has a similar list, **Banned IPs** in the [settings of FLHook](../reference/settings.md#bans), which is checked right when players join. Use this plugin if you need login IDs or exceptions. See also [Moderation](../moderation.md#bans).

## Commands

<!-- commands of ip_ban -->
### For admins

| Command | What it does | Right |
| --- | --- | --- |
| `.authchar <player>` | Lets the account of a character join even if its IP address or login ID is banned. | superadmin |
| `.reloadbans` | Reads the lists of banned IP addresses and login IDs again. | superadmin |
<!-- end -->

## Settings

<!-- settings of ip_ban -->
These are in the file `config/ip_ban.json`, and in the window under *Settings* > *IP Ban*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Ban message**<br>`banMessage` | What banned players see before they are kicked. | `You are banned, please contact an administrator` |
| **Banned IPs**<br>`bannedIps` | Players with one of these IP addresses are kicked. \* stands for anything, for example 10.0.\*, and ? for one character. | `192.0.2.*` |
| **Banned login IDs**<br>`bannedLoginIds` | Players with one of these login IDs are kicked. The login IDs are in the login\_ files in the folders of the accounts. | `example` |
| **Connections per IP**<br>`connectionsPerIp` | How many players can be online from the same IP address. Whoever joins after that is kicked, except for superadmins. 0 allows any number. | `0` |
| **Allowed accounts**<br>`allowedAccounts` | These accounts can join in any case. This is the name of the folder of the account, for example 12-3456abcd. The command .authchar adds the account of a character. | nothing |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "allowedAccounts": [],
    "banMessage": "You are banned, please contact an administrator",
    "bannedIps": [
        "192.0.2.*"
    ],
    "bannedLoginIds": [
        "example"
    ],
    "connectionsPerIp": 0
}
```

</details>
<!-- end -->
