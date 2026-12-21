# Interest v4 — wallet follow-up (slice 4)

Status: open follow-up for wallets outside this repository; only conceal-desktop remains. Last updated 2026-12-19, because conceal-wallet-sdk `v0.4.0` and conceal-next-wallet carry the v4 port, and a check of conceal-desktop found its bundled core copy predates V9. Earlier update 2026-12-16, because the WalletGreen balance (walletd) now prices unconfirmed deposits at node top + 1 instead of the unconfirmed sentinel. Earlier update 2026-12-15, because slice 4 closed: the integer v4 interest formula at the shared V9 lock height, the end of interest at lock height `7883456`, and withdrawals priced at the deposit's creation block from V9 ([DEC-0015](DECISIONS.md)). The CLI and the legacy wallet in this repository are done. Slice 4 does not edit the other repositories.

Roadmap: [roadmap.md](roadmap.md) slice 4. Impact map: [v9-impact.md](v9-impact.md) section E. Heights: [DEC-0014](DECISIONS.md) (V9), [DEC-0015](DECISIONS.md) (end of interest).

## What the chain does

The deposit transaction locks the principal in a multisignature output. It mints no interest. The number a wallet shows at deposit time is a preview of the future gain.

The chain adds interest on the withdrawal. `input_amount_visitor` counts a term-nonzero `MultisignatureInput` as `amount + getInterestForInput(input, spendHeight)`, which is what lets the withdrawal outputs exceed the stored principal. `getInterestForInput` calls `Currency::calculateInterest(amount, term, lockHeight)`. From a V9 spend height the lock height is the block that created the deposit output (`Blockchain::getDepositCreationHeight`). Below V9 it stays `spendHeight - term`, which is what historical blocks were validated with. The lock height picks the frame:

| Lock height | Frame |
| --- | --- |
| at or above `7883456` | 0 interest; the deposit output stays valid as a time lock |
| at or above V9 (`2250000` mainnet, `1200000` testnet) and one of the 12 month terms | v4 integer formula |
| above `depositHeightV3` and a multiple of the month term | v3 float formula, unchanged |
| otherwise | v2 or the legacy path, unchanged |

v4 is `floor(P * M * (i + M - 1) / 12000)` with `P` in atomic units, `M` the month count (1 to 12) and `i` the tier base rate in tenths of a percent (29 below 10,000 CCX, 39 below 20,000 CCX, 49 from 20,000 CCX). The month count is the index of the matching term `n * depositMinTermV3`, not a division. v3 computes the same algebra in binary32 `float`, so the atomic result differs on many amounts. Example: 20,001 CCX for 12 months pays `1200060000` atomic on v4 and `1200059904` on v3. A wallet that pays or expects a v3 figure for a V9 lock builds a withdrawal the node rejects.

A deposit locked below a boundary keeps that frame when it is withdrawn later, including after V9 or after `7883456`. Any wallet that prices a withdrawal must therefore use the creating block height. The tip or `tip - term` does not work: a late withdrawal makes `tip - term` drift into a later frame, and the node rejects outputs above the creation-frame interest.

## Per wallet

### concealwallet (CLI, this repository)

- Done in slice 4: `client_helper::confirm_deposit` now takes the prospective lock height and calls `calculateInterest`. `ConcealWallet::deposit` passes the local top plus one, the earliest block that can include the deposit. The real lock is never lower, so a quote taken when the top is `V9 - 1` already shows v4. A node that is behind the network still quotes from its own top.
- Withdrawal sums read the cached `deposit.interest` (`WalletTransactionSender::countDepositTotalSumAndInterestSum`, `countDepositsTotalSumAndInterestSum`, the deposit selection around `foundMoney`, and `WalletGreen` deposit selection). Deposits found by scanning are cached at the creating block height (`WalletUserTransactionsCache::insertNewDeposit`, `WalletGreen::insertNewDeposit`), which matches consensus from V9.
- Done in slice 4: the legacy wallet's own new deposits used to be priced at the unconfirmed sentinel (`uint32_t` max). The end-of-interest gate turns that into 0, and the withdrawal would then have dropped the interest. `WalletTransactionSender` now prices at node top + 1. `WalletUserTransactionsCache::onTransactionUpdated` re-prices at the creating block once the transaction confirms.
- Remaining edge: a wallet file whose cache was filled by a binary without slice 4, for a deposit created at or after V9, keeps that binary's figure until a rescan. No mainnet deposit can have a V9 lock height before activation, so this only matters for a binary that runs past V9 without slice 4.

### walletd

Same `WalletGreen` path as above. No separate formula. Rebuild against this core.

- Done 2026-12-16: the locked and unlocked deposit balances (`WalletGreen::updateBalance`, through `calculateDepositsAmount` in `src/Wallet/WalletUtils.cpp`) priced an unconfirmed deposit at the unconfirmed sentinel (`uint32_t` max), which the end-of-interest gate turns into 0, so the balance jumped on confirmation. It now prices it at node top + 1, the earliest block that can include it, so the frame (v3, v4, or none) follows that height; confirmation stores the real block height, which replaces it. This is display only: consensus prices the withdrawal from the creating block.
- Done 2026-12-16: each deposit's height is read in the same loop as its amount. A deposit whose transaction is missing from the container (not expected in practice) is skipped. The old code kept a separate height vector that a failed lookup made shorter, which paired later deposits with the wrong heights and read past its end.
- `WalletLegacy` keeps its own deposit sum and is unchanged.

### conceal-desktop

- `CurrencyAdapter::calculateInterest(amount, term, height)` calls `m_currency.calculateInterest(amount, term, height - term)`.
- `OverviewFrame::depositParamsChanged` and the pending rows of `DepositModel` pass the chain tip. For a new deposit the lock height is the tip, so `tip - term` can still be pre-V9 and the quote stays v3 while the chain will pay v4. After `7883456` the same subtraction can show interest that the chain will not pay.
- Confirmed rows of `DepositModel` (`ROLE_DEPOSIT_INTEREST`) also pass the tip, so `tip - term` equals the creation height only at the exact unlock block. Use `deposit.interest` or the creating height.
- Follow-up: pass the prospective lock height (tip) for new and pending deposits, pass the creating height for confirmed ones, and rebuild against this core.
- Checked 2026-12-19: the desktop builds from its own `cryptonote/` checkout, still on a July 2026 commit with no V9 constants. Its uncommitted `WalletGreen` deposit-unlock changes (`scheduleDepositUnlockJobs`, `insertNewDeposit` with a container) are already in this core, so they can be dropped when the checkout moves to this core.
- Desktop CI and releases clone `ConcealNetwork/conceal-core`. The branch check (`.github/checkout.sh`, `.bat`) switches `cryptonote/` to the core branch named like the desktop branch, else `development`. Tag releases build the default branch with no switch. A desktop release carries V9 only after the V9 core is on that upstream branch.
- The desktop `CMakeLists.txt` lists core sources by hand. `NetNode.cpp` in this core needs `src/P2p/AiDiscoveryService.cpp`, `AiProviderRegistry.cpp`, `AiProviderTypes.cpp`, and `AiProviderValidation.cpp` added to that list.

### conceal-next-wallet

- Done 2026-12-19: `quoteLockHeight` uses the known network or current height (fallback `UPGRADE_HEIGHT_V9`, display only), and a just-relayed deposit is priced at the scanned height. The notes below describe the earlier state.
- `lib/deposits/interest-calc.ts` calls SDK `calculateDepositInterest` with `lockHeight = 999999999` and computes `ear` / `eir` in JS for the displayed rate.
- `999999999` is above `7883456`. An SDK that mirrors the core gate returns 0 for that lock. Pass the real prospective lock height (current top) instead of a fixed far height.
- The atomic payout must come from the integer formula. The displayed APR can stay the nominal rate.

### conceal-wallet-sdk (`v0.3.7` tarball)

- Done in `v0.4.0` (2026-12-18): v4 integer formula in `BigInt` with one final division, the `7883456` end, and `UPGRADE_HEIGHT_V9 = 2250000` (mainnet only). The notes below describe the earlier state.
- Port `calculateDepositInterest` to the v4 formula and the lock-height selector above, including the `7883456` end.
- JS `number` is exact only to `2^53`. The numerator `P * M * (i + M - 1)` passes that near `1.25e13` atomic (about 12.5 million CCX) at 12 months, which is inside the 200M supply. Parse the atomic amount into `BigInt` before any multiply. Converting a `Number` that has already rounded does not recover the low bits. One final `BigInt` division by 12000.
- Matching v3's binary32 in JS does not match this core for V9 locks.

## Rollout

- Ship only in a binary that also carries slices 3, 3.5, and 3.6. Block header version stays 8 ([DEC-0014](DECISIONS.md)), so miners get no version signal. Operators move nodes together.
- Old wallets keep working for deposits locked below V9.
- Wallets that quote or cache interest for a V9 lock must use this formula before the height is reached.
