From Coq Require Import Arith Lia Bool.

Record Rights : Type := mkRights {
  r_read  : bool;
  r_write : bool;
  r_grant : bool;
  r_exec  : bool
}.

Definition rights_subset (a b : Rights) : Prop :=
  (r_read a = true -> r_read b = true) /\
  (r_write a = true -> r_write b = true) /\
  (r_grant a = true -> r_grant b = true) /\
  (r_exec a = true -> r_exec b = true).

Theorem rights_subset_refl : forall r : Rights, rights_subset r r.
Proof.
  intros r. unfold rights_subset. repeat split; auto.
Qed.

Theorem rights_subset_trans : forall a b c : Rights,
  rights_subset a b -> rights_subset b c -> rights_subset a c.
Proof.
  intros a b c [Hr1 [Hw1 [Hg1 He1]]] [Hr2 [Hw2 [Hg2 He2]]].
  unfold rights_subset. repeat split; auto.
Qed.

Record UntypedState : Type := mkUT {
  ut_total : nat;
  ut_used  : nat
}.

Definition ut_inv (u : UntypedState) : Prop :=
  ut_used u <= ut_total u.

Definition ut_retype (u : UntypedState) (req : nat) : option UntypedState :=
  if req <=? ut_total u - ut_used u
  then Some (mkUT (ut_total u) (ut_used u + req))
  else None.

Theorem ut_retype_preserves_inv : forall u req u',
  ut_inv u -> ut_retype u req = Some u' -> ut_inv u'.
Proof.
  intros u req u' Hinv Hret.
  unfold ut_retype in Hret.
  destruct (req <=? ut_total u - ut_used u) eqn:Hle.
  - injection Hret as <-. apply Nat.leb_le in Hle.
    unfold ut_inv in *. simpl. lia.
  - discriminate Hret.
Qed.

Definition cnode_slots : nat := 256.

Theorem slot_index_bounded : forall s : nat,
  s < cnode_slots -> s <= 255.
Proof.
  intros s Hs. unfold cnode_slots in Hs. lia.
Qed.
