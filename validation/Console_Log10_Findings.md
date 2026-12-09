# Log (10), v0.9.4.4

- 7254 binding traces recorded; final stats agree. Last discovery reports trace_dropped=0 and trace_suppressed=0.
- 73 successful replacements. These are binding events, not 73 distinct audible dialogue lines.
- 1e2a188d: line 3405, seq 2461, generation 3, stage=2, matched=1, reason=0. Previously observed preparation timing miss did not recur for this event.
- Nonzero resource_selector subset: 91 bindings, 73 matched, 18 unmatched across 12 IDs. All 12 unmatched IDs are absent from the current full pack index. This is a scoped result, not proof about every audible English line.
- Nine of these IDs occur in banks whose recorded PS5/Xbox SHA-256 values are identical (source-check.json). Selector presence alone is not unique bank attribution; some IDs occur in multiple banks.
- The unchanged-bank scan did not resolve 0c45c88c, 1ae8580b, 0f6ebd96. Earlier source audio review already found 0f6ebd96 unchanged; no new exact source attribution is asserted here for the remaining two.
- User previously listened to 169ed7ef and 0993b53c and confirmed their Xbox source remains English.
- Final runtime counters: timeout=0, stale=0, decoder_overflow=0, retire_deferred=0; worker ended with game_alive=0, broken=0, session result=0.
- Do not compute a dialogue success rate using all 7254 audio binding events. Zero-selector records include unclassified audio, and 95 reason=1 records require separate source attribution before any claim that they represent missed Mandarin dialogue.

No ELF or pack changed during this analysis.
