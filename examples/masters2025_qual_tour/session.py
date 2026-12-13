"""Prepare and change disposable data for the reload/filter exercises. The supplied data stays intact."""
import argparse
from pathlib import Path
import shutil

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
SESSION = ROOT / 'build/team_session'
FIRST = '00_C_seed0.txt'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=['prepare', 'update', 'add', 'break', 'restore', 'checks'])
    parser.add_argument('--directory', type=Path, default=SESSION, help='disposable session directory')
    args = parser.parse_args()
    session = args.directory.resolve()
    marker = session / '.ahcvis_tour_session'
    if args.action == 'prepare':
        if session.exists():
            if not marker.is_file():
                parser.error('Refusing to replace an unrecognized directory: ' + str(session))
            shutil.rmtree(session)
        session.mkdir(parents=True)
        marker.write_text('Masters 2025 qual walkthrough\n', encoding='utf-8')
        for folder in ['in', 'out', 'out_b']:
            shutil.copytree(HERE / 'data' / folder, session / folder)
    else:
        if not marker.is_file():
            parser.error('Run prepare first')
        if args.action in ('update', 'restore'):
            source = 'out_b' if args.action == 'update' else 'out'
            shutil.copyfile(HERE / 'data' / source / FIRST, session / 'out' / FIRST)
            (session / 'out' / (FIRST + '.hold')).unlink(missing_ok=True)
        elif args.action == 'add':
            for folder in ['in', 'out', 'out_b']:
                shutil.copyfile(HERE / 'data' / folder / FIRST, session / folder / '12_added.txt')
        elif args.action == 'break':
            path = session / 'out' / FIRST
            if path.exists():
                path.replace(path.with_name(FIRST + '.hold'))
        elif args.action == 'checks':
            # A syntactically valid output that must eventually leave the board.
            shutil.copyfile(HERE / 'data/in' / FIRST, session / 'in/90_invalid.txt')
            (session / 'out/90_invalid.txt').write_text('1 U\n' * 21, encoding='utf-8')
            shutil.copyfile(HERE / 'data/out_b' / FIRST, session / 'out_b/90_invalid.txt')
            # A deliberately truncated input: both loaders report a generation error.
            (session / 'in/91_error.txt').write_text('20 1\n', encoding='utf-8')
            for folder in ['out', 'out_b']:
                (session / folder / '91_error.txt').write_text('', encoding='utf-8')
            (session / 'in/98_input_only.txt').write_bytes((HERE / 'data/in' / FIRST).read_bytes())
            (session / 'out/99_output_only.txt').write_text('', encoding='utf-8')
    print('Ready:', session)
    print('checks: restart the viewer; update/break/restore: r; add: R')


if __name__ == '__main__':
    main()
