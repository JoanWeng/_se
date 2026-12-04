# 用 AI 與 minilib 學 Lean 數學證明

讀 [lean-minilib](https://github.com/ccc-lean/lean-minilib/) 的學習筆記。這是一個不依賴 Mathlib、
約 13,000 行的迷你數學函式庫，適合用來看懂 Lean 證明的骨架。

## 一句話：Lean 證明了什麼？

Lean 把「命題」當成型別，把「證明」當成該型別的一個項：

- `P : Prop` 是命題，`h : P` 是 `P` 的證明。
- `P → Q` 是函式：給 `P` 的證明，回傳 `Q` 的證明。
- `¬P` 定義成 `P → False`；`P ∧ Q` 是 pair；`P ∨ Q` 是 `Or.inl`／`Or.inr`。
- `∀ x, P x` 是依賴函式；`∃ x, P x` 是見證 `x` 加上證明。

所以寫證明就是用 tactic（`intro`、`cases`、`induction`、`rw`、`omega`、`grind` 等）
建構一個型別正確的程式，最後由 Lean 的小核心檢查。

## minilib 的公理

minilib 自己只新增四條公理：

1. `em`：排中律 `p ∨ ¬ p`
2. `Real`：實數型別
3. 實數是有序域
4. 實數完備性（Dedekind）

其餘代數、機率結構由 class 欄位提供。CI 會逐一執行
`#print axioms` 稽核，出現 `sorryAx` 或白名單外公理就失敗。

## 我看懂的幾個證明

### 1. 德摩根律需要排中律

`Minilib/Logic.lean`：

```lean
axiom em (p : Prop) : p ∨ ¬ p

theorem demorgan_and {p q : Prop} : ¬ (p ∧ q) ↔ ¬ p ∨ ¬ q := by
  ...
```

`¬(p ∨ q) → ¬p ∧ ¬q` 不需要 `em`；但 `¬(p ∧ q) → ¬p ∨ ¬q` 需要對 `¬p` 分情況。
這讓我具體看到「構造性」與「經典邏輯」的差別。

### 2. Russell 悖論

```lean
theorem russell {α : Type} (r : α → α → Prop) :
    ¬ ∃ s, ∀ x, r x s ↔ ¬ r x x := by
  intro ⟨s, hs⟩
  have h := hs s
  have hn : ¬ r s s := fun hr => h.mp hr hr
  exact hn (h.mpr hn)
```

假設存在 `s`，取 `x = s` 得 `r s s ↔ ¬ r s s`，兩邊都推出矛盾。

### 3. Cantor 定理

`Minilib/Function.lean` 用對角集合 `D = {x | x ∉ f x}` 證明沒有 `α → Set α` 的滿射。
若 `f a = D`，則 `a ∈ f a ↔ a ∉ f a`，再用 `em` 分情況得矛盾。
這和 Russell 悖論是同一個自我指涉骨架。

### 4. 質數有無限多個

`Minilib/NumberTheory.lean` 把「無限」寫成「對任意 `n`，存在更大的質數」：

```lean
theorem exists_prime_gt (n : Nat) : ∃ p, n < p ∧ Prime p := by
  ...
```

取 `n! + 1` 的質因數 `p`。若 `p ≤ n`，則 `p ∣ n!` 且 `p ∣ n! + 1`，
所以 `p ∣ 1`，和 `p ≥ 2` 矛盾。

### 5. `√2` 無理的算術核心

```lean
theorem no_sqrt_prime {p : Nat} (hp : Prime p) (x : Nat) :
    ∀ y : Nat, y ≠ 0 → x * x ≠ p * y * y := by
  ...
```

用無窮遞降：若 `x² = p y²`，由 Euclid 引理得 `p ∣ x`，寫 `x = pk`，
代回得 `y² = p k²`，得到更小的解，與強歸納矛盾。取 `p = 2` 就是 `√2` 無理。

### 6. 二項式定理與 Lagrange 定理

- `Minilib/Binomial.lean` 對任意交換環證 `(a+b)ⁿ = Σ C(n,k)aᵏbⁿ⁻ᵏ`，用歸納與 Pascal 恆等式。
- `Minilib/FiniteGroup.lean` 用陪集分割證明 `|H| ∣ |G|`，把「陪集一樣大、相異陪集不相交」都形式化。

## 集合就是謂詞

`Minilib/Set.lean` 的定義是：

```lean
abbrev Set (α : Type) := α → Prop
```

所以 `a ∈ s` 就是 `s a`，集合運算就是邏輯運算；外延性用 `funext` 和 `propext` 證明。

## AI 的角色

我的流程是：先自己猜證明策略 → 請 AI 解釋每一行 tactic 對 goal 的影響 →
自己改寫並用 Lean 編譯。AI 很會翻譯語法和提供直覺，但常常給出編譯不過的 proof；
最後仍以 Lean 的錯誤訊息和 kernel 為準。

## 重現

```sh
git clone https://github.com/ccc-lean/lean-minilib.git
cd lean-minilib
lake build
```

自行檢查公理依賴：

```lean
import Minilib

#print axioms Minilib.russell
#print axioms Minilib.NumberTheory.exists_prime_gt
```

```sh
lake env lean Check.lean
```

## 總結

Lean 證明的不是「看起來有道理」，而是「在明確公理下存在一個型別正確的證明項」。
minilib 讓我看懂：排中律從哪裡來、自我指涉為何矛盾、Euclid 證明的細節、
無窮遞降如何寫成強歸納，以及形式化如何把「顯然」拆成可檢查的引理。

## 參考

- [lean-minilib](https://github.com/ccc-lean/lean-minilib/)
- [用 Lean 學 AI 數學證明](https://cccbook.github.io/cccbook2026/%E9%9B%BB%E8%85%A6/%E6%95%B8%E5%AD%B8/%E7%94%A8Lean%E5%AD%B8AI%E6%95%B8%E5%AD%B8%E8%AD%89%E6%98%8E/)
