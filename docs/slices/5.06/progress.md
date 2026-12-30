# Progress — slice 5.06

Dated status notes for [slice.md](slice.md). Append; do not rewrite history.

When this slice finishes, tick it in the [roadmap](../../roadmap.md) Status table and add an entry below.

## Entry shape

```markdown
## YYYY-MM-DD — Slice 5.06 (file)

What changed:
Checks:
Live result:
Next:
```

---

## 2026-12-29 — Slice 5.06 (opened)

What changed: slice opened for the remaining deposit issue in [DEC-0020](../../DECISIONS.md#dec-0020-deposit-records-are-reconciled-by-identity-not-by-index-after-a-rescan-or-a-transaction-drop). [slice.md](slice.md) records the goal, scope, current `file:line` sites, the reproducing-tests-first plan, and the pitfalls. No source or test change.

Checks: none yet. [DEC-0019](../../DECISIONS.md#dec-0019-the-wallet-cache-has-its-own-512-mib-limit-checked-on-save-and-load) and [DEC-0020](../../DECISIONS.md#dec-0020-deposit-records-are-reconciled-by-identity-not-by-index-after-a-rescan-or-a-transaction-drop) were read. Line numbers in [slice.md](slice.md) were taken from `development` on 2026-12-29.

Live result: none.

Next: add the reproducing tests for `createAddressList` with `reset`, `exportWallet` at `SAVE_KEYS_AND_TRANSACTIONS`, and `SAVE_ALL` after `deleteAddress`, and record that they fail on the current tree.

## 2026-12-29 — Slice 5.06 (reproducing tests, before the fix)

What changed: added `tests/UnitTests/WalletGreenDepositIdentity.cpp`. The wallets are created in a temporary directory and the chain comes from `TestBlockchainGenerator`. No source change yet.

Checks: `./build/tests/unit_tests --gtest_filter='WalletGreenDepositIdentity.*'` on the unfixed tree: 5 tests ran, 5 failed. In the messages below, `hashOfTransaction` looks a transaction up by the ID that the deposit holds.

- `CreateAddressListWithResetKeepsDepositLinks` and `ExportKeysAndTransactionsKeepsDepositLinks`:
  - `depositHash` against `hashOfTransaction(wallet, deposit.creatingTransactionId)`: "no transaction with this ID".
  - `depositId` is 0, `transaction.firstDepositId` is 1.
  - `wallet.withdrawDeposit(depositId, hash)` throws `std::system_error` with description "Invalid argument".
- `SaveAllAfterDeleteAddressKeepsDepositLinks`:
  - `depositHash` against `hashOfTransaction(wallet, deposit.creatingTransactionId)`: "no transaction with this ID".
  - `wallet.withdrawDeposit(depositId, hash)` throws `std::system_error` with description "Invalid argument".
- `SaveAllAfterDeleteAddressKeepsSpendingLink`: `creatingTransactionId` names the withdrawal instead of the deposit transaction, and `spendingTransactionId` gives "no transaction with this ID".
- `DepositOfDeletedAddressHasNoCreatingTransaction`: `creatingTransactionId` is 1, a transaction of another address, instead of `WALLET_INVALID_TRANSACTION_ID`.

The deposit amount, interest, term, heights, lock state, and locked balance matched in the first three tests, so only the links were wrong.

Live result: none. The operator's own data directory was not used.

Next: fix `insertDeposit` and `filterOutTransactions`.

## 2026-12-29 — Slice 5.06 (fix)

What changed, in `src/Wallet/WalletGreen.cpp` and `WalletGreen.h`:

- `insertDeposit`: when the wallet already has a deposit with this transaction hash, it returns the existing ID and refreshes only `creatingTransactionId`. Amount, interest, term, heights, lock state, and `spendingTransactionId` are left alone.
- `filterOutTransactions`: also fills a copy of the deposits, with `creatingTransactionId` and `spendingTransactionId` moved to the new numbering. `saveWalletCache` saves that copy. The deposits of the open wallet are not changed.
- If the transaction itself was dropped, the ID becomes `WALLET_INVALID_TRANSACTION_ID`, so it cannot name an unrelated transaction. An ID that is already outside the transaction list is saved as it is.

Serialized names and types and the `saveWalletCache` size fallback are unchanged.

Checks:

- `WalletGreenDepositIdentity.*` and `WalletGreenCache.*`: 17 of 17 passed, in each of 3 repeats.
- `UnitTests` with the exclusion filter from `tests/CMakeLists.txt`: 1180 of 1180 passed before the change, 1185 of 1185 after it. The difference is the 5 new tests.
- `WalletApi*`, which that filter excludes: the same 200 tests fail before and after the change.

Live result: none.

Not verified, or left as it is:

- A `SAVE_KEYS_ONLY` reset after `deleteAddress` was not tested as a recovery. Only the case after an unsent transaction was, as [DEC-0020](../../DECISIONS.md#dec-0020-deposit-records-are-reconciled-by-identity-not-by-index-after-a-rescan-or-a-transaction-drop) says.
- Wallets already saved with wrong deposit indexes are not repaired on load.
- walletd RPC values have no `WalletService` test.
- From code reading only: `m_uncommitedTransactions` is also keyed by transaction ID, and a `SAVE_ALL` that drops a DELETED transaction does not renumber it. An unsent transaction after the dropped one would be reloaded under the wrong ID. Not part of this slice.
- From code reading only: a deposit of a deleted address stays in the deposit list without a creating transaction. walletd `getDeposit` returns an error for it, and the conceal-wallet deposit list would throw on it.

Next: tick the [roadmap](../../roadmap.md) Status row and update the [DEC-0020](../../DECISIONS.md#dec-0020-deposit-records-are-reconciled-by-identity-not-by-index-after-a-rescan-or-a-transaction-drop) status, after review.

## 2026-12-29 — Slice 5.06 (conceal-wallet guard)

What changed: `src/ConcealWallet/ConcealWallet.cpp` adds `depositCreationHeight`, used by the deposit export, `list_deposits`, and `deposit_info`. These three only need the creation height. They used to call `getTransaction(deposit.creatingTransactionId)` with no guard. A deposit of a deleted address now has `WALLET_INVALID_TRANSACTION_ID` after the fix above, so that call threw and stopped the whole listing. The helper uses the creating transaction's height when the ID is in range, and otherwise `Deposit::height`. walletd `getDeposit` is unchanged and still returns an error for such a deposit.

Checks: `ConcealWallet` target builds. No test was added; the path needs `deleteAddress`, which conceal-wallet does not expose.

Live result: none.

Next: close DEC-0020 and tick the roadmap row, after review.

## 2026-12-30 — Slice 5.06 (closed)

What changed: roadmap slice 5.06 marked done. [DEC-0020](../../DECISIONS.md#dec-0020-deposit-records-are-reconciled-by-identity-not-by-index-after-a-rescan-or-a-transaction-drop) status set to Accepted. Entry appended to [progress-v9.md](../../progress-v9.md).

Checks: none beyond prior entries in this file.

Live result: none.

Next: none for this slice. [DEC-0019](../../DECISIONS.md#dec-0019-the-wallet-cache-has-its-own-512-mib-limit-checked-on-save-and-load) may reconsider `SAVE_KEYS_AND_TRANSACTIONS` as a save fallback separately.
