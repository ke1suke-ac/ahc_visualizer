"""AHC026 constraints/generation method; two greedy solvers, no external dependencies.
A moves obstructing suffixes onto the shortest stack.
B prefers a stack whose smallest box has the largest number (later removal).
RNG sequences need not match the official generator for the same seed.
"""
from pathlib import Path
import random
import json
ROOT = Path(__file__).resolve().parent / 'data'
for directory in ('in', 'out', 'out_b'):
    (ROOT / directory).mkdir(parents=True, exist_ok=True)
results = []
for seed in range(3):
    values = list(range(1, 201))
    random.Random(26000 + seed).shuffle(values)
    original = [values[i:i+20] for i in range(0, 200, 20)]
    name = f'{seed:04d}.txt'
    (ROOT / 'in' / name).write_text('200 10\n' + '\n'.join(' '.join(map(str, row)) for row in original) + '\n')
    record = {'name': name}
    for strategy, directory in [('shortest', 'out'), ('later', 'out_b')]:
        stacks = [row[:] for row in original]
        operations = []
        cost = 0
        for box in range(1, 201):
            source = next(i for i, row in enumerate(stacks) if box in row)
            at = stacks[source].index(box)
            if at + 1 < len(stacks[source]):
                candidates = [i for i in range(10) if i != source]
                target = min(candidates, key=lambda i: len(stacks[i])) if strategy == 'shortest' else max(candidates, key=lambda i: (min(stacks[i], default=201), -len(stacks[i])))
                suffix = stacks[source][at+1:]
                operations.append((suffix[0], target+1))
                stacks[target].extend(suffix)
                del stacks[source][at+1:]
                cost += len(suffix)+1
            assert stacks[source][-1] == box
            stacks[source].pop()
            operations.append((box, 0))
        assert len(operations) <= 5000 and not any(stacks)
        (ROOT / directory / name).write_text(''.join(f'{v} {i}\n' for v, i in operations))
        record[strategy] = {'operations': len(operations), 'cost': cost, 'score': max(1, 10000-cost)}
    results.append(record)
(ROOT / 'expected.json').write_text(json.dumps(results, indent=2)+'\n')
print(json.dumps(results, indent=2))
