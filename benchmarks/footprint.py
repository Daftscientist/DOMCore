"""Compare installed wheels with Linux smaps, one fresh interpreter per sample."""
import argparse
import gc
import json
from pathlib import Path
import statistics
import subprocess
import sys


def sample():
    def memory():
        return {line.split(':')[0]: int(line.split()[1]) for line in
                Path('/proc/self/smaps_rollup').read_text().splitlines()
                if line.startswith(('Pss:', 'Rss:', 'Private_Dirty:'))}

    values = {'start':memory()}
    from domcore import Window
    values['import'] = memory()
    html = '<!doctype html><style>article{display:grid;width:400px}</style>' + '<article>Hello</article>'*100
    live = []
    for i in range(10):
        w = Window(html)
        assert w.document.querySelector('article').getBoundingClientRect().width == 400
        live.append(w)
        if not i:
            values['first'] = memory()
    values['ten'] = memory()
    del w, live
    gc.collect()
    values['collected'] = memory()
    return values


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--runs', type=int, default=5)
    args = parser.parse_args()
    if args.runs == 0:
        print(json.dumps(sample()))
    else:
        runs = [json.loads(subprocess.check_output([sys.executable, __file__, '--runs', '0']))
                for _ in range(args.runs)]
        medians = {stage: {key: statistics.median(s[stage][key] for s in runs)
                           for key in row} for stage, row in runs[0].items()}
        print(json.dumps({'unit':'KiB','medians':medians,'samples':runs},indent=2))
