# B1+ Swedish vocabulary

Start with [study.csv](study.csv). Filter `batch` to 1 or 2 for
50 new entries at a time. Each batch mixes everyday situations, linking
ideas, work and decisions, paperwork and nuances of meaning. Each entry
teaches one sense with an English gloss, short bilingual example, reusable
Swedish pattern and a usage note. For example, *Gäller kortet på tåget?*
teaches validity, not the other meaning of *gälla* ("concern").

[ranked.csv](ranked.csv) contains **3,000 distinct entries in
total**, including the 100 study entries. Filter `status` to `candidate`
to see the 2,900 automated suggestions. These need sense and usefulness
review before teaching. Each row links to a specific `sense_key` in the
Kindle catalog. The study examples, notes and glosses are AI-authored,
not independently reviewed by a Swedish teacher. Neither file changes
the illustrated [pilot word list](../cards/words.csv). New study entries can be shown as
text cards before artwork is available.

The `example_sv` and `example_en` columns are a pair. For candidates,
edit [examples.csv](examples.csv), keeping the headword and
`sense_key` together. Rebuild the ranking, then repack the SD deck. The
build rejects missing, duplicate, stale or mismatched sense links. Example
coverage is not approval of the underlying sense or its translation.

Candidate example sources (see [credits](credits/ATTRIBUTION.md)):

* `lexin-pair`: Lexin Swedish–English examples matched to the catalog's
  Swedish text, then paired by example ID within the same entry.
* `kindle-mt` / `catalog-mt`: examples from the Kindle quality overlay or
  Lexin catalog for that sense, translated locally with
  [Helsinki-NLP OPUS-MT sv-en](https://huggingface.co/Helsinki-NLP/opus-mt-sv-en)
  ([CTranslate2 conversion](https://huggingface.co/gaudi/opus-mt-sv-en-ctranslate2)).
* `adapted` / `new`: AI-revised pairs or newly written examples. These
  include shorter wording for the screen and corrections to literal
  translations. The full set has not had a human language review.

## How selection works

* **B1+ is a target, not a CEFR rating.** Require at least two B1–C1
  document occurrences in SVALex, with mean B1/B2/C1 frequency greater
  than 1.3 times mean A1/A2 frequency. `a1` through `c1` are normalized
  occurrences per million words in learner texts, not sense frequencies.
  The TSV has 15,686 rows; five have empty lemmas. The remaining 15,681
  distinct lemma/tag pairs represent 15,314 spellings.
* Exclude the pilot, match by spelling and part of speech, and use accepted
  verb forms and expression entries from the Kindle catalog. `svalex_form`
  shows the source spelling with spaces instead of underscores, before
  completing *få reda på*, *lägga märke till*, *ta hand om* and *ta hänsyn till*.
  A study row pins its exact sense. For candidates prefer a primary sense,
  then one with an example, among senses with both a Swedish definition and
  English gloss. `sense_count` counts possible catalog matches, including
  ones without English. Examples are joined after selection, so adding a
  sentence never changes a word's score or its selected sense.
* Score up to 35 points for general reach (Kelly SweWaC per million, or
  8 Sidor article counts for expressions), 25 for increased exposure at
  higher levels, 20 for phrases, multiple senses or construction cues, and
  20 for document spread. Missing evidence earns no reach points but stays
  blank, not zero. The score prioritizes review, not difficulty. Keep one
  row per spelling, reserve space for the study entries and sort by score.

## Rebuild the dictionary offline

Run from this repository with Python 3 (standard library only):

    python3 dictionary/build.py ../svensk-ordbok-for-kindle dictionary/sources

The sibling catalog `build/catalog-v4.jsonl` and aggregate
`data/linguistic/expression-frequency.json` were taken from
`svensk-ordbok-for-kindle` at `15ce202212fd1239fb18f7f960e235532249c36c`.
The local, Git-ignored `dictionary/sources/` folder needs
[SVALex_v2.tsv](https://cental.uclouvain.be/cefrlex/static/resources/sv/SVALex_v2.tsv)
and [kelly-lmf.xml](https://svn.spraakbanken.gu.se/sb-arkiv/pub/lmf/kelly/kelly.xml)
(save the latter under the indicated name). The build checks SHA-256
hashes of all four inputs and rewrites only `dictionary/ranked.csv`.
To change a study meaning, update the corresponding sense key, gloss,
example and note together in `study.csv`, then rebuild.

## Dictionary attribution and reuse

The combined B1+ selection and ranking adapt the following sources by
filtering, joining, scoring and adding learner material. Use the combined
data under **[CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/)**:
noncommercial use, attribution and share-alike. Retain the source notices
and identify changes when sharing. This does not relicense the upstream
datasets, software, fonts or original pilot.

* Thomas François, Elena Volodina, Ildikó Pilán and Anaïs Tack (2016).
  [SVALex: a CEFR-graded lexical resource for Swedish foreign and second
  language learners](https://cental.uclouvain.be/cefrlex/svalex/download/).
  LREC 2016, Slovenia. SVALex v2, CC BY-NC-SA 4.0.
* Elena Volodina and Sofie Johansson Kokkinakis (2017).
  [Swedish Kelly](https://doi.org/10.23695/6act-rs25), Språkbanken,
  [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).
  See also [Kilgarriff et al. (2014)](https://doi.org/10.1007/s10579-013-9251-2).
* Ali Myftiu (2026). *Svensk-svensk ordbok*, adapted from Svenska ord,
  LEXIN (Språkbanken, Göteborgs universitet), Svenska ord, fourth edition,
  and Lexin: Svensk-engelskt lexikon (Isof). Includes SALDO, 8 Sidor and
  AI-generated material. [Full credits](credits/ATTRIBUTION.md)
  and [CC BY 4.0 data notice](credits/LICENSE-DATA).
