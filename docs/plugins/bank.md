# Bank

<!-- description of bank -->
Gives every account a bank, in which all of its characters can store credits.
<!-- end -->

All characters of an account share one bank, so it is an easy way to move credits from one character to another. For example, `/bank deposit 500000` on one character and `/bank withdraw 500000` on the other.

- The amounts are in the file `banks.sqlite`, next to the folder `Accts` with the characters. Include it in your [backups](../operating.md#backups).
- The game corrupts characters that are worth more than around 2 billion credits. The bank refuses withdrawals that would get too close to this.
- If players make new characters just to bank their starting credits, set a **Minimum play time**.

See also [Rename](rename.md), which can move whole characters to another account, and `/givecash` in FLHook itself.

## Commands

<!-- commands of bank -->
### For players

| Command | What it does |
| --- | --- |
| `/bank balance` | Shows how many credits are in the bank that all characters on your account share. |
| `/bank deposit <amount>` | Moves credits from this character to your bank. |
| `/bank withdraw <amount>` | Moves credits from your bank to this character. |
<!-- end -->

## Settings

<!-- settings of bank -->
These are in the file `config/bank.json`, and in the window under *Settings* > *Bank*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Maximum character value**<br>`maximumCharacterValue` | Withdrawals are refused if they would bring the total value of a character (credits, ship and cargo) above this. Characters are corrupted at around 2 billion, so that limit applies even if this is higher or 0. | `1800000000` |
| **Blocked systems**<br>`blockedSystems` | Credits can't be deposited or withdrawn in these systems. | `fp7_system` |
| **Minimum play time**<br>`minimumPlayTime` | How many minutes a character must have been played before it can use the bank, for example 60. This stops players from making new characters just to bank their starting credits. 0 switches it off. | `0` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "blockedSystems": [
        "fp7_system"
    ],
    "maximumCharacterValue": 1800000000,
    "minimumPlayTime": 0
}
```

</details>
<!-- end -->
