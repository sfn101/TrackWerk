W=$(cygpath -w $PWD); python -I mk21.py && pwsh -NoProfile -File "$W\\b.ps1" twentyfirst 2>&1 | tail -40; python -I lab21.py "$W"; ls screens21* screens22*
