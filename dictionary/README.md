# B1+ Swedish vocabulary

*Gäller kortet på tåget?* means "Is the pass valid on the train?"
In *Vad gäller det?* ("What's it about?"), *gälla* means "concern".
Each entry in [study.csv](study.csv) teaches one meaning with a bilingual
example, an English definition, a Swedish phrase pattern and a usage note.

Filter `batch` to `1` or `2` for 50 entries at a time. Both batches cover
everyday situations, work, decisions and paperwork, along with ways to
connect ideas and express shades of meaning.

[ranked.csv](ranked.csv) includes all 100 study entries. Filter `status`
to `candidate` to see the 2,900 suggestions the script picked. An AI
language review covered all 2,900 and changed 680 entries: 511 example
pairs and 323 English glosses, with some entries getting both changes.
These are still suggestions, not teacher-certified study material.
The study examples, notes and English definitions are AI-generated.
They haven't had an independent review by a Swedish teacher.

The 50 [pilot words](../cards/words.csv) are separate from the 3,000
ranked entries. You can use a text card for any word without artwork.

## Edit an example

Each `sense_key` identifies one meaning in the Kindle catalog. If you change
a meaning in `study.csv`, update the key, definition, example and note
together. For candidates, edit [examples.csv](examples.csv) and keep the
word with its `sense_key`. To correct the English gloss for that same
sense, put the correction in the optional `meaning` column. Leave it
empty to use the catalog gloss. Don't edit `ranked.csv` directly:
rebuilding it replaces those edits. A gloss correction doesn't move a
candidate into the 100 study entries.

[Rebuild the ranking](#rebuild-the-dictionary-offline), then
[repack the SD deck](../README.md#build-the-deck). The builder pairs
`example_sv` with `example_en` and rejects missing, duplicate, outdated
or mismatched entries. It can't tell you whether a translation is right.
If you change text on one of the [200 illustrated cards](../cards/illustrated/),
[refresh the artwork](../cards/README.md#refresh-the-200-additional-cards)
so the picture shows the corrected text.

The `source` column records where each pair came from (see [credits](credits/ATTRIBUTION.md)):

* `lexin-pair`: The Swedish text matches the catalog. Lexin links it to
  the English translation by example ID within the same entry.
* `kindle-mt` / `catalog-mt`: A local model translated examples from the
  Kindle quality overlay or Lexin catalog:
  [Helsinki-NLP OPUS-MT sv-en](https://huggingface.co/Helsinki-NLP/opus-mt-sv-en)
  ([CTranslate2 conversion](https://huggingface.co/gaudi/opus-mt-sv-en-ctranslate2)).
* `adapted` / `new`: AI revised or wrote these examples. Some revisions
  shorten a sentence to fit the screen or correct a literal translation.

## How selection works

B1+ is a target for learners, not a CEFR rating for individual words.
Words must appear in at least two SVALex documents at levels B1 through
C1. Their mean frequency across B1, B2 and C1 must exceed 1.3 times the
mean across A1 and A2.

Columns `a1` through `c1` count occurrences per million words in learner
texts across all meanings. Five of the 15,686 SVALex rows have no lemma.
The remaining 15,681 distinct lemma and tag pairs cover 15,314 spellings.

The script skips pilot words and matches spellings and parts of speech
against the Kindle catalog, including accepted verb forms and expressions.
`svalex_form` shows the source spelling with spaces instead of underscores,
before the script completes *få reda på*, *lägga märke till*, *ta hand om*
and *ta hänsyn till*.

For a study word, `sense_key` fixes the meaning. For a candidate, the
script considers meanings with both a Swedish definition and an English
translation. It prefers the primary meaning, then one with an example.
`sense_count` includes all possible matches, even those without English.
The script adds the bilingual examples after ranking, so editing a sentence
doesn't change the score or the chosen meaning.

Scores set review priorities. They don't measure difficulty.

| Points available | What counts |
| ---: | --- |
| 35 | Frequency per million words in Kelly SweWaC, or the number of 8 Sidor articles for expressions without Kelly data |
| 25 | How much more often the word appears at higher levels |
| 20 | Phrases, multiple meanings and clues about how to use the word in a sentence |
| 20 | How many learner documents contain the word |

Missing counts earn no points and stay blank in the CSV. The script keeps
one row per spelling, reserves room for all study entries and sorts by score.

## Rebuild the dictionary offline

To [build a deck](../README.md#build-the-deck), use the included CSVs.
You only need these four files to rebuild the ranking:

1. In `../svensk-ordbok-for-kindle`, use `build/catalog-v4.jsonl` and
   `data/linguistic/expression-frequency.json` from revision
   `15ce202212fd1239fb18f7f960e235532249c36c`.
2. In `dictionary/sources/` (which Git ignores), save
   [SVALex_v2.tsv](https://cental.uclouvain.be/cefrlex/static/resources/sv/SVALex_v2.tsv)
   and [kelly-lmf.xml](https://svn.spraakbanken.gu.se/sb-arkiv/pub/lmf/kelly/kelly.xml).
   Rename the downloaded `kelly.xml` to `kelly-lmf.xml`.

From the repository root, run:

    python3 dictionary/build.py ../svensk-ordbok-for-kindle dictionary/sources

The script uses the Python 3 standard library, checks all four SHA-256
hashes and rewrites only `dictionary/ranked.csv`.

## Dictionary attribution and reuse

The B1+ dictionary combines and filters the sources below, scores the
entries and adds examples and notes for learners. The combined data is
available under [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/).
Use it only for noncommercial purposes. When sharing it, credit the
sources, keep their notices, identify your changes and share adaptations
under the same license. The original datasets, software, fonts and pilot
cards keep their own terms.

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
