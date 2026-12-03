# STORY_GEN — generating and grading scripts to a measured beat grammar

How to make a machine write our 9–11 line shorts, and how to fail them cheaply. Every claim below carries a
URL; where a number is ours it says so and shows the arithmetic. The companion file is `SCRIPT_SWIPE.md`
(37 sourced openings, 23/37 stated-consequence payoffs, median sentence 9 words, median clause 5).

The short version, before the evidence:

- Hard counts are not something a language model does reliably. Counting belongs in code, not in the prompt
  ([Yuan et al., 2024](https://arxiv.org/html/2406.17744); [Pyatkin et al., 2025](https://arxiv.org/html/2507.02833v1)).
- A deterministic checker is a better judge than a model judge for everything a regex can see, and a worse one
  for everything it cannot. Use both, in that order.
- Our own gap rule (1.5–2.1 s, longest before the reveal) is not a house tic. It is the single best-evidenced
  number in the whole spec: pauses before high-surprise punchlines run 1.37 s vs 1.01 s in 828 professional
  sets ([DPV, 2026](https://arxiv.org/pdf/2605.00143v1)).

---

## 1 · Constrained generation — what actually holds a count

Five families, each with what it measured.

| method | mechanism | what was measured | source |
|---|---|---|---|
| **Grammar-constrained decoding (GCD)** | compile a formal grammar to a pushdown automaton; mask any token that would leave the language | LLaMA-13B on SynthIE information extraction: **F1 13.4 unconstrained → 31.5 constrained**, against 34.6 for a finetuned T5 | [Geng et al., EMNLP 2023](https://arxiv.org/html/2305.13971v6) |
| **Constrained semantic decoding (Synchromesh)** | prune partial programs against syntax, scope and type rules as they are generated | "substantial complementary gains … and effectively preventing run-time errors"; the paper opens by noting 47% of failures in a prior code-generation study were syntax/typing/runtime rather than wrong-output | [Poesia et al., ICLR 2022](https://arxiv.org/html/2201.11227v1) |
| **FSM index / Outlines** | precompute, per vocabulary token, the set of allowed next states; regex or CFG over tokens | cost drops to **O(1) on average per generated token** instead of O(N) over the vocabulary, and the output structure is *guaranteed*, not hoped for | [Willard & Louf, 2023](https://arxiv.org/html/2307.09702v4) |
| **Instruction-level length control (LIFT-DPO)** | train on preference pairs where the shorter response is preferred when it meets the stated length | state-of-the-art models "fail to follow such maximum word length instructions adequately"; the trained model then beats GPT-4, Llama 3 and Mixtral on length-instructed evals | [Yuan et al., 2024](https://arxiv.org/html/2406.17744) |
| **Verifier / best-of-N** | sample N completions, rank with a trained verifier, keep the top one | verification "scales more effectively with increased data than a finetuning baseline" — the result that made best-of-N standard | [Cobbe et al., 2021](https://arxiv.org/html/2110.14168v2) |

The negative result that matters just as much: models **overfit the constraint templates they were trained on**.
On IFBench — 58 new verifiable out-of-domain constraints — leading models including Qwen3-32B and Claude 4
Sonnet score **below 50%**, after scoring well on the 25-template benchmark they had seen
([Pyatkin et al., 2025](https://arxiv.org/html/2507.02833v1)). A model that can hit "5 words" on our prompt
today has learned our prompt, not the skill.

### Why this does not solve our problem by itself

Token-level grammars constrain *tokens*. We constrain *words*, and a word is 1–4 tokens; worse, we constrain
per-line word counts, which is a counting predicate over a variable-length string, not a regular language over
the vocabulary. Outlines' own framing is per-token state over a vocabulary of ~10⁴ entries
([Willard & Louf](https://arxiv.org/html/2307.09702v4)). So a grammar can guarantee:

- the script is valid JSON with exactly N `lines` fields (structure),
- each line ends at a sentence boundary (punctuation),
- no line exceeds a token budget (an upper bound, not a count).

It cannot guarantee "4–7 words". That must be verified after the fact. This is the division of labour the rest
of the document assumes: **structure in the decoder, counts in the checker.**

### Best-of-N has a ceiling, and it is measurable

Optimizing against an imperfect proxy reward rises, peaks, then falls — Goodhart's law, measured. Gao et al.
show the curve for both RL and best-of-N, with the coefficients scaling smoothly in reward-model size
([Gao et al., ICML 2023](https://arxiv.org/abs/2210.10760)). Two readings for us:

1. A **learned** scorer (an LLM judge, a reward model) will be gamed by N samples. Cap N, or stop at the peak.
2. A **deterministic** checker cannot be gamed this way — it has no gradient to exploit. Its failure mode is
   different and worse: every sample fails the same rule for the same reason, and N buys nothing. Sample at
   high temperature, or repair rather than resample.

---

## 2 · Critic loops — what works, what quietly makes it worse

### The positive results

- **Self-Refine**: same model generates, critiques itself, rewrites. **~20% absolute average improvement across
  7 tasks**, preferred by humans and automatic metrics over one-pass generation
  ([Madaan et al., NeurIPS 2023](https://arxiv.org/abs/2303.17651)). Note the task mix: dialog, code,
  sentiment reversal — style and surface, not hard counting.
- **CriticGPT**: a critic trained on human-inserted bugs. Its critiques were preferred over ChatGPT's in
  **63% of cases on naturally occurring bugs**, and a human+CriticGPT team beat an unassisted human **more than
  60%** of the time ([OpenAI, 2024](https://openai.com/index/finding-gpt4s-mistakes-with-gpt-4)). The gain came
  from fewer nitpicks and fewer hallucinated problems — i.e. from *precision*, not from more critique.
- **Rubric scoring**: give the judge an explicit rubric rather than "is this good".
  - Prometheus (13B, open) scores **Pearson 0.897** with human evaluators across 45 custom rubrics, vs GPT-4
    0.882 and GPT-3.5 0.392; humans preferred its feedback to GPT-4's 58.67% of the time
    ([Kim et al., ICLR 2024](https://arxiv.org/html/2310.08491)).
  - G-Eval (GPT-4 + chain-of-thought + form-filling) reaches **Spearman 0.514** on summarization, beating all
    prior automatic metrics ([Liu et al., EMNLP 2023](https://arxiv.org/html/2303.16634)).
  - So: a 13B model with a good rubric is roughly a GPT-4 judge. Rubric quality is the lever, not model size.

### The negative results — read these before building a loop

- **Intrinsic self-correction degrades reasoning.** GPT-3.5 on GSM8K: **75.9 → 75.1 → 74.7** over two
  self-correction rounds; GPT-4: **95.5 → 91.5 → 89.0**. Only *oracle* feedback (being told the answer was
  wrong) helped — 75.9 → 84.3 ([Huang et al., ICLR 2024](https://arxiv.org/html/2310.01798)). A model asked to
  find its own errors mostly invents them.
- **But it can fix what it is told about.** Given the error *location*, models correct it; the failure is
  localisation, not repair ([Tyen et al., ACL 2024 Findings](https://aclanthology.org/2024.findings-acl.826/)).
  This is the whole argument for a checker that emits `line 4: 8 words (max 7)` rather than "make it tighter".
- **Judges are biased in three specific ways**, at a level of agreement that otherwise looks fine: GPT-4 matches
  human preference **>80%**, the same as humans match each other — *and* shows position, verbosity and
  self-enhancement bias ([Zheng et al., NeurIPS 2023](https://arxiv.org/html/2306.05685)).
- **Position bias is not subtle.** Swapping the order of two answers let **Vicuna-13B beat ChatGPT on 66 of 80
  queries** with ChatGPT as judge. Mitigation: *Balanced Position Calibration* — evaluate both orders and
  aggregate ([Wang et al., EMNLP 2023](https://arxiv.org/abs/2305.17926)).
- **Verbosity bias is worth ~0.04 Spearman at the leaderboard level.** Regressing it out of AlpacaEval raised
  correlation with Chatbot Arena from **0.94 to 0.98**
  ([Dubois et al., 2024](https://arxiv.org/html/2404.04475v1)). For us verbosity bias is fatal: a judge that
  prefers longer lines will fight our 4–7 word rule every time.
- **Self-preference has a mechanism, not just a symptom.** An LLM's ability to recognise its own text predicts
  how much it favours it, linearly, under controlled finetuning
  ([Panickssery et al., NeurIPS 2024](https://arxiv.org/html/2404.13076)). Never let the generator's family
  judge its own output unblinded.

### What this implies for a critic loop here

1. The critic must be **a different model family** from the generator, or not a model at all.
2. The critic must return **locations and rule IDs**, never adjectives.
3. Score **absolute rubric items**, not pairwise preferences — pairwise is where position and verbosity bias
   live.
4. If you must use pairwise, run both orders and average; that single change is the difference between a
   judge and a coin with opinions.

---

## 3 · Beat grammar as data

Four published formalisms, in descending order of how machine-readable they already are.

**Save the Cat (15 beats, as percentages).** Blake Snyder's sheet maps each beat to a *percentage of script*,
not a page count in the abstract: Opening Image **0–1%**, Theme Stated 5%, Set-Up 1–10%, Catalyst **10%**,
Debate **10–20%**, Break into Two 20%, B Story 22%, Fun and Games 20–50%, Midpoint 50%, Bad Guys Close In
50–75%, All Is Lost 75%, Dark Night of the Soul 75–80%, Break into Three 80%, Finale 80–99%, Final Image
99–100% ([savethecat.com](https://savethecat.com/get-started)). Because they are percentages, they convert to
seconds by multiplication — which is exactly what a short needs.

**Harmon's story circle (8 steps).** You / Need / Go / Search / Find / Take / Return / Change — a compression of
Campbell to eight stages, built for episodic TV where each episode is ~20 minutes
([Reedsy](https://www.reedsy.com/blog/guide/story-structure/dan-harmon-story-circle/)). It is a *character*
grammar, not a timing grammar: it says what must happen, never when.

**PAS and AIDA.** Problem → Agitate → Solution; Attention → Interest → Desire → Action
([PAS](https://targetinternet.com/resources/copywriting-how-to-use-the-pas-formula);
[AIDA](https://en.wikipedia.org/wiki/AIDA_%28marketing%29)). These are the closest published relatives of our
opening: PAS's "agitate" is our cost, and its three moves are three lines. AIDA is the weaker fit — Desire has
no analogue in a story where the narrator wants nothing.

**The only formalism I found that maps beats to seconds for vertical video.** Filmustage's "Beat Engine", from
Chinese vertical-drama production practice: episodes **60–120 s**, split Hook **0–15 s**, Friction **15–60 s**,
Spike **60–90 s**, Button **last 5–10 s**; draft a timestamp skeleton *before* dialogue; the button is "cut on
the question, not the answer"
([Filmustage](https://filmustage.com/blog/how-to-write-a-vertical-drama-script/)). This is craft writing, not a
controlled study — but it is the only published second-level beat map for the format we are actually in, and it
agrees with our own measurements (see below).

### What the seconds look like in our grammar

Using our own rate of 170 wpm = **2.833 words/s** (`AUDIO_RULES.md`, via `INDEX.md`) and our own gap band:

| lines | words/line | gap | speech | + gaps | runtime |
|---|---|---|---|---|---|
| 9 | 4 | 1.5 s | 12.7 s | 12.0 s | **24.7 s** |
| 9 | 7 | 2.1 s | 22.2 s | 16.8 s | **39.0 s** |
| 11 | 4 | 1.5 s | 15.5 s | 15.0 s | **30.5 s** |
| 11 | 7 | 2.1 s | 27.2 s | 21.0 s | **48.2 s** |

**Consequence, and it is a real defect in the brief:** the 9–11 line grammar tops out at **48.2 s**. The
60–180 s band cannot be reached by adding lines inside the rule — you would need ~17 lines (60 s ÷ (5.5 words ÷
2.833 + 1.8 s gap) = 16.5), or a 3.28 s gap. Every conforming script is 25–48 s, and `film4` (33.4 s) sits
exactly where the arithmetic says it should. Either the band or the line count is wrong; §6 makes this a
checker rule so it cannot be forgotten again.

### Two empirical anchors for shape and pacing

- **Six emotional arcs** — rags-to-riches, tragedy, man-in-a-hole, Icarus, Cinderella, Oedipus — recovered from
  **1,327 Project Gutenberg stories** by three independent methods (matrix decomposition, supervised and
  unsupervised learning) ([Reagan et al., EPJ Data Science 2016](https://epjdatascience.springeropen.com/articles/10.1140/epjds/s13688-016-0093-1)).
  Our lane's shape is Icarus-inverted or man-in-a-hole: a rule that raises you, then prices you.
- **Shot lengths in Hollywood film have become more correlated with their neighbours over 70 years**, with
  power spectra approaching 1/f — i.e. cutting rhythm is a structured signal, not noise
  ([Cutting, DeLong & Nothelfer, Psych. Sci. 2010](https://journals.sagepub.com/doi/10.1177/0956797610361679),
  150 films, 1935–2005). Our 1.5–1.8 s cut is at the short end of that distribution; the finding says the
  *variability* around it is what reads as rhythm.

### What the TikTok annotation study actually found

9,654 videos, 77 theory-driven structural variables annotated by a multimodal LLM, predictive gains over
account-size and video-age baselines that the authors themselves call "modest but consistent". The hook variable
is defined as the opening move in the **first 3–5 seconds** (adapted from Labov); the most common hooks are
provocative question/statement **29.3%**, in medias res **25.7%**, surprising image **22.3%**. And the honest
line: "most annotated variables were not associated with platform success"
([Paekivi & Karjus, 2026](https://arxiv.org/html/2606.16053v1)). Read that as permission to optimise the
grammar and stop pretending we can predict the algorithm.

---

## 4 · Punchline engineering

### The timing result, which is also our gap rule

828 professional Chinese stand-up performances, 86 hours, with audience vote rates. Pauses **before
high-surprise punchlines average 1.37 s vs 1.01 s before low-surprise ones** — a 0.36 s / **35.6%** increase,
t(1638)=6.15, p<0.001. Splitting by skill: high performers go **1.14 s → 1.61 s (+41.2%)**, low performers
**0.84 s → 1.07 s (+27.4%)**. Temporal features outperform semantic incongruity overall; peak incongruity
partial r = 0.10, distance-shift r = 0.09
([DPV framework, 2026](https://arxiv.org/pdf/2605.00143v1)).

Three things follow, and they are not opinions:

1. **1.5–2.1 s is the right band** for a pause before a turn — 1.37–1.61 s is where professional timing lives,
   and our floor is one notch above the population mean because our lines are shorter than a stand-up beat.
2. **The longest gap before the reveal is not decoration; it is the skill signal.** The difference between a
   good and a mediocre performer in that dataset is *where* they lengthen, not how funny the words are.
3. **Silence is a content cue.** A gap that is filled with a music bed is not a gap; this is why the checker
   cannot be a text-only tool (see §6).

### Structure: the comic triple, and why the third item is the joke

McKeague's framework for the Comic Triple: the first component establishes the setup, the second **reinforces**
the pattern, the third **contradicts** it
([Comedy Studies 12(2), 2021](https://www.semanticscholar.org/paper/Comedy-comes-in-threes:-developing-a-conceptual-for-McKeague/bbdd86d131f2ead9179fba8581f4e602c8faefa9)).
The load-bearing word is *reinforces*: without item two the third item is merely a non-sequitur. In our grammar
this is lines 2 and 3 — the second application of the rule that teaches the viewer the pattern, so line 4 can
break it.

That paper is a conceptual framework, not an experiment. It is the best available formalisation, and it is
honest about being one.

### Position: the joke lives in the last word

West & Horvitz built a corpus of satirical headlines paired with de-humored edits and found humour "tends to
reside in the **final words**", particularly noun phrases — the last words function as a "**micro-punchline**".
Editors removing the joke overwhelmingly **replace one phrase with another**, rarely delete, almost never add
([AAAI 2019](https://arxiv.org/html/1901.03253)). Two practical rules fall out:

- Rewrite the **last two words**, not the last line, when a payoff is flat.
- Specificity is carried by the noun phrase in final position. "It was my dad" beats "it was someone close to me"
  for the same reason a headline's last noun carries the satire.

Corroborating mechanism, from ERP work: joke comprehension decomposes into **surprise registration followed by a
coherence/frame-shifting stage** — the brain needs a beat between the turn and the resolution
([Coulson & Kutas, 2001](https://pubmed.ncbi.nlm.nih.gov/11742718/)). That is the
physiological version of the gap before the payoff.

### Measured difficulty: humour is hard to score, let alone write

SemEval-2020 Task 7 (Humicroedit, 15k headlines rated 0–3 for funniness) drew **48 teams** for the regression
subtask; the official baseline RMSE was **0.575**, and the leaderboard is a dense cluster just under it
([Hossain et al., SemEval 2020](https://aclanthology.org/2020.semeval-1.98.pdf)). Systems can rank jokes a
little better than chance; nobody has a funniness model. Do not build one. Build a *conformance* model, and let
humans own funniness.

---

## 5 · Automated script scoring — what exists, and how well it was validated

| tool | what it scores | validation | verdict for us |
|---|---|---|---|
| **Flesch–Kincaid** (1975, US Navy) | grade level from sentence length + syllables | formula: 0.39 × (words/sentences) + 11.8 × (syllables/words) − 15.59 ([ref](https://en.wikipedia.org/wiki/Flesch%E2%80%93Kincaid_readability_tests)) | Useful as a *drift alarm* on line 1, useless on 4–7 word lines (the formula's variance collapses at short lengths) |
| **Coh-Metrix** | cohesion, readability, syntactic complexity, lexical diversity — indices computed over a text | validated across large corpora in the 2004 paper and the 2014 book ([Graesser et al.](https://pubmed.ncbi.nlm.nih.gov/15354684/)) | The reference implementation of "many text indices at once"; ours needs ~5, not 100 |
| **textstat** | Python implementation of FK, Gunning Fog, SMOG, etc. | open source, permissive, widely used ([github](https://github.com/textstat/textstat)) | Use it for the readability line only; do not let it near the beat grammar |
| **ScriptBook** | box-office, genre, MPAA rating, audience demographics from a screenplay | claimed **87% box-office prediction accuracy** on models trained over 100k screenplays; the Black List partnership was announced and **dead within 48 hours** under industry attack ("snake oil garbage" — Keith Calder) ([ScriptBook's own account](https://www.scriptbook.io/blog-black-list-scriptbook-2017)) | The cautionary tale. A number that predicts the *market* is not a number that predicts the *script* |
| **Emotional-arc analysis** | sentiment trajectory over narrative time | 1,327 books, three independent methods agreeing on six shapes ([Reagan et al.](https://epjdatascience.springeropen.com/articles/10.1140/epjds/s13688-016-0093-1)) | The one *validated* pacing metric that transfers: sample sentiment at 10 points, name the shape |
| **Shot-length statistics** | cut rhythm | 150 films, 70 years, 1/f spectra ([Cutting et al.](https://journals.sagepub.com/doi/10.1177/0956797610361679)) | Applies to the finished film, not the script — but it validates "pacing is measurable" |

The pattern across this table: **scoring that was validated was validated against a proxy** (grade level, box
office, human funniness ratings), and every proxy is weaker than the thing we care about. The only scoring we
can trust is scoring against a rule we wrote down ourselves. Which is §6.

---

## 6 · Our spec as a checker

A deterministic pass over the text, before any model sees it again. Thirteen rules; each is a regex, a count, or
an argmax. Each is stated with what it **cannot** catch, because the list of things a text checker cannot see is
the actual design document.

### The rules

| # | rule | pass condition | cannot catch |
|---|---|---|---|
| **1** | `LINE_COUNT` | 9 ≤ non-empty lines ≤ 11 | Whether two clauses written on one line are really two lines. A 12-word sentence split by a comma passes as line + line once someone reformats it. |
| **2** | `WORDS_PER_LINE` | every line 4–7 tokens (whitespace split, punctuation stripped, contractions and hyphenated compounds = 1) | Filler vs load-bearing. "And then it was gone" and "The town took my father" are both 5. |
| **3** | `TOTAL_WORDS` | 36–77 (implied by 1+2); **warn** outside 50–63, the band around the 57-word reference film | Pacing. Seven monosyllables are ~1.4 s; five Latinate words are ~1.9 s. Word count is not duration. |
| **4** | `NO_QUESTION` | zero `?` in the script; last line does not open with who/what/when/where/why/how/did/do/does/would/could/can/is/are/was/were | A question wearing a statement's clothes: "I wondered whether she would come back." Also rejects the one genuine question in the 37 (the portal ending) — by design, since the lane chooses a statement 92% of the time. |
| **5** | `PAYOFF_IS_CONSEQUENCE` | last line: declarative; main verb past tense; subject is a noun/pronoun other than "you"; contains ≥1 consequence marker (`became, ended, stopped, never, still, now, turned, kept, cost, took, gave, died, left, stayed`) or a proper noun | Whether the consequence is *interesting*, or whether it follows from the rule. It also rejects the 6/37 unresolved-image payoffs ("It had a new message, side B.") and the 5/37 narrator admissions where the last line is imperative ("Tell me about her.") — correct behaviour, and the reason the checker is advisory on shape. |
| **6** | `OPENING_RULE_WITH_COST` | line 1 matches a rule frame (`never|must not|don't|every time|each time|if you|only one rule|costs|takes|pays`) **and** a cost token from the measured cost table (body/age/year/memory/name/number/money/$/rent/door/taken/disappear/forever) | Whether the rule is legible in one hearing, whether the cost is physical rather than abstract, whether anyone would care. |
| **7** | `TENSE_AND_PERSON` | ≥70% of lines contain a past-tense verb or past-time adverb; ≥1 first-person pronoun in lines 1–3; no `you` before the final line | Deadpan. Irony, understatement and tonal flatness are invisible to POS tags. A script can pass 7 and still wink. |
| **8** | `GAP_COUNT_AND_BAND` | `len(gaps) == n−1`; every gap 1.5 ≤ g ≤ 2.1 s | Whether the gap is audible. With a music bed there are no gaps at all, and the checker cannot hear it. (This is the failure `DEVILS_ADVOCATE.md` already names.) |
| **9** | `LONGEST_GAP_BEFORE_REVEAL` | `argmax(gaps) ∈ {n−3, n−2}` — the gaps immediately before the last two lines — and `max(gaps) ≥ 1.9` | Whether the pause is earned. A 2.1 s silence before a weak line is worse than 1.5 s before a strong one. |
| **10** | `NO_PAD` | adjacent-line content-word Jaccard ≤ 0.5; no shared bigram across two lines; no line is a substring of another | Semantic repetition in fresh words — the model restating the rule three ways, which is the commonest failure mode and reads as competent. |
| **11** | `PAYOFF_APPLIES_NOT_DECLARES` | no `every time|never|must|only one rule` in the last line — the law is applied, not restated | A payoff that applies the law in new vocabulary and still reads as a restatement. |
| **12** | `RUNTIME` | `total_words/2.833 + sum(gaps) + 0.5` inside 60–180 s | Nothing. This one is arithmetic, and it **fails every conforming script** — see below. |
| **13** | `NOT_SWIPE_COPY` | ≤4-token overlap with any of the 37 SCRIPT_SWIPE openings | Structural plagiarism: same rule, different nouns, no shared n-gram. |

### The runtime rule is a bug report, not a gate

No script passes rules 1, 2, 8 and 12 simultaneously. Max conforming runtime is 48.2 s (§3); the band's floor is 60 s.
Applied to `film4` — 9 lines, 57 words, 7 gaps measuring 0.90–2.12 s, 33.4 s total — the checker returns:

- **1–3 pass** (9 lines, 57 words, inside 50–63)
- **8 fails**: min gap 0.90 s < 1.5 s
- **9 fails or ties**: with gaps spanning 0.90–2.12, the argmax may not be before the last two lines
- **12 fails**: 33.4 s < 60 s

So the one film we have measured fails its own spec on two counts. That is the most useful output the checker
will ever produce, and it is why rule 12 should report `SPEC_CONFLICT` rather than `SCRIPT_FAIL`.

### What the checker cannot see at all

- **Whether the silence is silence.** Bed, room tone, tail reverb.
- **Whether the caption sits on a chest**, or the frame is a blue void — the failures `DEVILS_ADVOCATE.md`
  documents.
- **Whether the voice is deadpan.** Prosody is not in the text.
- **Whether the story is worth telling.** No rule above touches it, and rule 5's markers can be satisfied by
  nonsense.

That list is the argument for keeping a human in the loop at exactly one point: after the checker, on shape and
tone only.

---

## 7 · The three techniques most likely to work with a small model

Ordered by expected yield per unit of engineering. All three assume the checker exists.

**1 · Checker-gated rejection sampling with a hard N and a diversity floor.**
Generate k candidates at high temperature, run rules 1–13, keep every candidate that passes all hard rules,
then rank the survivors by a cheap soft score (readability, Jaccard spread, gap-profile distance from `film4`). Small models
fail *consistently*, so k alone is not enough — the second half is a repair pass (technique 3) on the modal
failure. Precedent: verifier-ranked sampling beat finetuning scaling
([Cobbe](https://arxiv.org/html/2110.14168v2)), and the Goodhart curve
([Gao](https://arxiv.org/abs/2210.10760)) is the reason the ranker must be deterministic, not learned.

**2 · Slot-constrained decoding to a line schema.**
Decode a JSON object with exactly `n` string fields, one per line, each under a token budget, via an FSM/grammar
decoder ([Outlines](https://arxiv.org/html/2307.09702v4), [GCD](https://arxiv.org/html/2305.13971v6)). This
removes the two failures small models make most: wrong line count and merged lines. It does **not** fix word
count — tokens ≠ words, and models' length compliance is poor even at 70B
([Yuan](https://arxiv.org/html/2406.17744), [IFBench](https://arxiv.org/html/2507.02833v1)) — so rule 2 stays in
the loop. Constrain structure, verify counts.

**3 · Error-localised line repair, one line per call.**
When a rule fails, re-prompt with only: the failing line index, the current line, the rule, and the count. Small
models repair what they are pointed at and hallucinate errors when asked to find them — that is the exact
division in [Tyen et al.](https://aclanthology.org/2024.findings-acl.826/) and the reason
[Huang et al.](https://arxiv.org/html/2310.01798) shows self-correction *lowering* scores (GPT-4 GSM8K 95.5 →
89.0). Never ask for "a better version of the whole script": that is the loop that degrades.

Two things not to build: a learned funniness scorer (SemEval's 48 teams and 0.575 baseline say no), and a
pairwise LLM judge without order-swapping (swapping the order alone let Vicuna-13B beat ChatGPT on 66 of 80 queries, per [Wang et al.](https://arxiv.org/abs/2305.17926)).

---

## 8 · Open questions this document does not settle

1. **Is 4–7 words a real constraint or an artefact of 9 lines?** The corpus's own median sentence is 9 words and
   median clause 5 (`SCRIPT_SWIPE.md` §5). Clauses, not sentences, are what our 4–7 band matches — so the rule
   is "one clause per line", and word count is a proxy. Untested.
2. **Does the 1.5–2.1 s band survive a music bed?** No data. The DPV result is about *perceived* pause in live
   performance with audience noise, not digital silence between synthesised lines.
3. **Does the payoff-shape distribution hold at 9–11 lines?** The 62/16/14/8 split is measured on 90-second to
   3-minute stories (`SCRIPT_SWIPE.md` §4) and we have one 9-line film. n=1.
4. **Does any of this beat a human writer on time-to-publish?** Not measured. The checker measures conformance,
   and conformance is not quality — it is the floor a quality attempt has to stand on.

---

## Sources

| claim | URL |
|---|---|
| Grammar-constrained decoding, F1 13.4→31.5 | https://arxiv.org/html/2305.13971v6 |
| Synchromesh / constrained semantic decoding | https://arxiv.org/html/2201.11227v1 |
| FSM index, O(1) per token | https://arxiv.org/html/2307.09702v4 |
| Length-instruction failure, LIFT-DPO | https://arxiv.org/html/2406.17744 |
| IFBench, 58 constraints, <50% | https://arxiv.org/html/2507.02833v1 |
| Verifiers and best-of-N | https://arxiv.org/html/2110.14168v2 |
| Reward-model overoptimization | https://arxiv.org/abs/2210.10760 |
| Self-Refine, ~20% absolute | https://arxiv.org/abs/2303.17651 |
| Self-correction degrades (75.9→74.7; 95.5→89.0) | https://arxiv.org/html/2310.01798 |
| Correct given error location | https://aclanthology.org/2024.findings-acl.826/ |
| MT-Bench judge agreement >80% + biases | https://arxiv.org/html/2306.05685 |
| Position bias, 66/80, calibration | https://arxiv.org/abs/2305.17926 |
| Length-controlled AlpacaEval 0.94→0.98 | https://arxiv.org/html/2404.04475v1 |
| Self-preference / self-recognition | https://arxiv.org/html/2404.13076 |
| Prometheus 0.897 Pearson | https://arxiv.org/html/2310.08491 |
| G-Eval 0.514 Spearman | https://arxiv.org/html/2303.16634 |
| CriticGPT 63% preferred | https://openai.com/index/finding-gpt4s-mistakes-with-gpt-4 |
| Save the Cat 15 beats as % | https://savethecat.com/get-started |
| Harmon story circle | https://www.reedsy.com/blog/guide/story-structure/dan-harmon-story-circle/ |
| PAS | https://targetinternet.com/resources/copywriting-how-to-use-the-pas-formula |
| AIDA | https://en.wikipedia.org/wiki/AIDA_%28marketing%29 |
| Vertical drama beats in seconds (0–15/15–60/60–90/last 5–10) | https://filmustage.com/blog/how-to-write-a-vertical-drama-script/ |
| TikTok 77 variables, hook 3–5 s | https://arxiv.org/html/2606.16053v1 |
| Six emotional arcs, 1,327 stories | https://epjdatascience.springeropen.com/articles/10.1140/epjds/s13688-016-0093-1 |
| Shot lengths, 150 films, 1/f | https://journals.sagepub.com/doi/10.1177/0956797610361679 · https://pubmed.ncbi.nlm.nih.gov/20424081/ |
| DPV: pauses 1.37 s vs 1.01 s, +35.6% | https://arxiv.org/pdf/2605.00143v1 |
| Comic Triple framework | https://www.semanticscholar.org/paper/Comedy-comes-in-threes:-developing-a-conceptual-for-McKeague/bbdd86d131f2ead9179fba8581f4e602c8faefa9 |
| Final-word micro-punchline | https://arxiv.org/html/1901.03253 |
| Joke comprehension ERP, frame-shifting | https://pubmed.ncbi.nlm.nih.gov/11742718/ |
| SemEval-2020 Task 7, 48 teams, baseline 0.575 | https://aclanthology.org/2020.semeval-1.98.pdf |
| Flesch–Kincaid formula | https://en.wikipedia.org/wiki/Flesch%E2%80%93Kincaid_readability_tests |
| Coh-Metrix | https://pubmed.ncbi.nlm.nih.gov/15354684/ |
| textstat | https://github.com/textstat/textstat |
| ScriptBook, 87% claim, 48-hour collapse | https://www.scriptbook.io/blog-black-list-scriptbook-2017 |
