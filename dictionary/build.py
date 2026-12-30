"""Build the B1+ review queue from pinned, local data. No device or network access."""
import csv
import hashlib
import json
import math
import re
import sys
import xml.etree.ElementTree as ET
from collections import defaultdict
from pathlib import Path

HERE = Path(__file__).resolve().parent
LEVELS = ('a1', 'a2', 'b1', 'b2', 'c1')
# SVALex tag stem -> Kelly and Kindle tags.
TAGS = {'NN': ('nn', 'subst.'), 'VB': ('vb', 'verb'), 'JJ': ('av', 'adj.'),
        'AB': ('ab', 'adv.'), 'PP': ('pp', 'prep.'), 'KN': ('kn', 'konj.'),
        'SN': ('sn', 'konj.')}
EXPAND = {'ta hand': 'ta hand om', 'ta hänsyn': 'ta hänsyn till',
          'lägga märke': 'lägga märke till', 'få reda': 'få reda på'}
STUDY_FIELDS = ('batch', 'word', 'meaning', 'swedish', 'english', 'pattern',
                'usage', 'topic', 'sense_key')


def checked(path, digest):
    if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
        raise ValueError(f'{path.name}: source has changed; review the new version first')
    return path


def kelly_index(path):
    index = defaultdict(float)
    for node in ET.parse(path).iter('FormRepresentation'):
        entry = {a.get('att'): a.get('val') for a in node}
        if entry['source'].lower() == 'swewac' and entry['rawFreq']:
            key = entry['writtenForm'].lower(), entry['partOfSpeech']
            index[key] = max(index[key], float(entry['wpm'].replace(',', '.')))
    return index


def kindle_index(path):
    index = defaultdict(list)
    with path.open(encoding='utf-8') as f:
        for line in f:
            record = json.loads(line)
            entry = record['entry']
            pos = entry['part_of_speech']
            head = entry['headword']
            forms = {head}
            if pos == 'verb':
                # The catalog also lists passive forms (synas under synar)
                # and shortened forms without the particle. Neither is a lemma alias.
                verb, *particles = head.split()
                for form in record['accepted_inflections']:
                    base, *rest = form.split()
                    if rest == particles and (not base.endswith('s') or verb.endswith('s')):
                        forms.add(form)
            for word in forms:
                index[word, pos].append(record)
    return index


def eligible(svalex, kindle, excluded):
    with svalex.open(encoding='utf-8') as f:
        for row in csv.DictReader(f, delimiter='\t'):
            raw = row['word'].replace('_', ' ')
            word = EXPAND.get(raw, raw)
            pos = row['tag'][:2]
            if pos not in TAGS or word in excluded or len(word) < 2:
                continue
            if not re.fullmatch('[a-zåäö]+(?:[ -][a-zåäö]+)*', word):
                continue
            # The modal lär has no English sense here. Do not import lär = teaches.
            if pos == 'VB' and word == 'lär':
                continue
            freq = [float(row['level_freq@'+level]) for level in LEVELS]
            docs = sum(int(float(row['nb_doc@'+level])) for level in LEVELS[2:])
            early, later = sum(freq[:2]) / 2, sum(freq[2:]) / 3
            if docs < 2 or later <= 1.3 * early:
                continue
            senses = kindle.get((word, TAGS[pos][1]), [])
            if ' ' in word:
                senses = senses + kindle.get((word, 'uttryck'), [])
            if senses:
                yield word, raw, row['tag'], freq, docs, early, later, senses


def rank(svalex, kelly, kindle, phrases, excluded, study):
    best = {}
    for word, raw, tag, freq, docs, early, later, senses in eligible(svalex, kindle, excluded):
        pos = tag[:2]
        chosen = study.get(word)
        matches = [s for s in senses if s['lexical_evidence'].get('definition') and
                   (s['sense_key'] == chosen['sense_key'] if chosen else s['lexical_evidence'].get('english'))]
        if not matches:
            continue
        # Infinitives like sticka map to distinct verb paradigms. Do not guess.
        heads = {s['entry']['headword'] for s in matches if s['entry']['part_of_speech'] == 'verb'}
        if len(heads) > 1:
            continue
        sense = max(matches, key=lambda s: (s['is_primary_sense'], bool(s['lexical_evidence']['examples'])))
        evidence = sense['lexical_evidence']
        wpm = kelly.get((word, TAGS[pos][0]))
        articles = phrases.get(word, {}).get('articles')
        # Missing web counts aren't claims of zero occurrences. For phrases,
        # use independent 8 Sidor article counts when Kelly has no observation.
        reach = (math.log1p(wpm) / math.log1p(400) if wpm is not None
                 else math.log1p(articles or 0) / math.log1p(250))
        progression = (later - early) / (later + early + 10)
        difficulty = (0.5 if ' ' in word else 0) + 0.25 * min(2, len(senses) - 1)
        if evidence.get('valency_pattern') or evidence.get('constructions') or evidence.get('cue'):
            difficulty += 0.25
        spread = math.log1p(docs) / math.log1p(40)
        score = round(35 * min(1, reach) + 25 * progression
                      + 20 * min(1, difficulty) + 20 * min(1, spread), 2)
        if word in best and best[word]['score'] >= score:
            continue
        best[word] = dict(word=word, pos=TAGS[pos][1], score=score,
                          status='study' if chosen else 'candidate',
                          meaning=chosen['meaning'] if chosen else '; '.join(evidence['english']),
                          definition_sv=evidence['definition'],
                          sense_key=sense['sense_key'], kindle_headword=sense['entry']['headword'],
                          sense_count=len(senses), svalex_form=raw, svalex_tag=tag, b1_plus_docs=docs,
                          **dict(zip(LEVELS, freq)), kelly_per_million=wpm, articles_8sidor=articles)
    return sorted(best.values(), key=lambda r: (-r['score'], r['word']))


def load(kindle_dir, sources):
    catalog = checked(kindle_dir/'build/catalog-v4.jsonl',
                      '2fcb7a62327d75dcbd432cd1a6230491c98a2e937ae1754789de5db8f0e3c9e7')
    phrases = checked(kindle_dir/'data/linguistic/expression-frequency.json',
                      '7e3d9705b06a94e70d95b1b2eb4e18d97764db75ae63a4e065c0dc76e16ae9bb')
    svalex = checked(sources/'SVALex_v2.tsv',
                     'bd58cf3aff3a6aeffa837af0f0fc675b8bd1a24d68b86e9dc74ea4539dd61815')
    kelly = checked(sources/'kelly-lmf.xml',
                    'e1fc52d0879956f396916997f130ec64d1d18bca23136effbfd369168e712282')
    counts = json.loads(phrases.read_text(encoding='utf-8'))['by_phrase']
    return svalex, kelly_index(kelly), kindle_index(catalog), counts


def attach_examples(selected, study):
    with (HERE / 'examples.csv').open(encoding='utf-8', newline='') as file:
        examples = {}
        for row in csv.DictReader(file):
            key = row['sense_key']
            if not key or key in examples:
                raise ValueError(f'Missing or duplicate example sense: {key}')
            examples[key] = row
    for row in selected:
        example = (study.get(row['word']) if row['status'] == 'study'
                   else examples.pop(row['sense_key'], None))
        if not example or example['word'] != row['word'] or example['sense_key'] != row['sense_key']:
            raise ValueError(f"Missing or mismatched example for {row['word']}: {row['sense_key']}")
        if not all((example.get(lang) or '').strip() for lang in ('swedish', 'english')):
            raise ValueError(f"Incomplete example for {row['word']}")
        if row['status'] == 'candidate' and example.get('meaning'):
            if not example['meaning'].strip():
                raise ValueError(f"Blank gloss override for {row['word']}")
            row['meaning'] = example['meaning']
        row['example_sv'] = example['swedish']
        row['example_en'] = example['english']
    if examples:
        raise ValueError(f'{len(examples)} example senses are no longer in the ranking')


def main(kindle_dir, sources):
    with (HERE / 'study.csv').open(encoding='utf-8', newline='') as f:
        reader = csv.DictReader(f)
        if reader.fieldnames != list(STUDY_FIELDS):
            raise ValueError(f'Expected study columns: {STUDY_FIELDS}')
        entries = list(reader)
    if not entries or len({r['word'].casefold() for r in entries}) != len(entries) or any(
            None in r or not all((r.get(key) or '').strip()
                                for key in ('batch', 'word', 'meaning', 'swedish', 'english')) or
            (r['sense_key'] and not all(v and v.strip() for v in r.values())) for r in entries):
        raise ValueError('Check for duplicate, incomplete or malformed study entries')
    # Only catalog-linked senses can be scored; all words still belong to the deck.
    study = {r['word']: r for r in entries if r['sense_key']}
    excluded = {r['word'].lower() for r in entries if not r['sense_key']}
    rows = rank(*load(kindle_dir, sources), excluded, study)
    missing = set(study) - {r['word'] for r in rows}
    if missing:
        raise ValueError(f'No eligible matching sense for {sorted(missing)}')
    # Curated choices stay in the pool even when frequency alone puts them below the cut.
    ranked_count = 3050 - len(excluded)
    remaining = ranked_count - len(study)
    selected = []
    for row in rows:
        if row['word'] not in study:
            if not remaining:
                continue
            remaining -= 1
        selected.append(dict(rank=len(selected) + 1, **row))
    if len(selected) != ranked_count:
        raise ValueError(f'Expected {ranked_count} unique entries, found {len(selected)}')
    if len({r['sense_key'] for r in selected}) != len(selected):
        raise ValueError('Multiple spellings matched the same sense; review the lemma mapping')
    if any(not r['meaning'].strip() or not r['definition_sv'].strip() for r in selected):
        raise ValueError('Missing English gloss or Swedish definition')
    attach_examples(selected, study)
    with (HERE / 'ranked.csv').open('w', encoding='utf-8', newline='') as out:
        writer = csv.DictWriter(out, fieldnames=selected[0].keys(), lineterminator='\n')
        writer.writeheader()
        writer.writerows(selected)
    print(f'{len(selected)} ranked, including {len(study)} study entries')


if __name__ == '__main__':
    if len(sys.argv) != 3:
        raise SystemExit('Usage: python3 dictionary/build.py KINDLE_REPOSITORY SOURCE_DIRECTORY')
    main(Path(sys.argv[1]), Path(sys.argv[2]))
