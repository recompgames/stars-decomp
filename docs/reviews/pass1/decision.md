# Pass 1 review: decision (2026-12-25)

Inputs: metrics.md, sample.md, correctness.md, structure.md.

| Segments | Decision | Why |
|--|--|--|
| 18, 24 | pass 2 structural | sample averages 6.7 and 5.0; comments of an older style, the two longest functions |
| all others (1-17, 19-23, 25-34) | pass 2 mechanical, shared names only | targets met, sample averages 7.7 to 9.7; flag words have several names, 48 used globals are still `_maybe` |

- Correctness comes first: what correctness.md lists as weak evidence is fixed before a segment is moved.
- Folder layout: accepted by the owner, steps 1 and 2 of structure.md (folders by subject, twelve segments split). No function crosses segments.
- Pass 3: only for a segment that averages below 7 of 10 in the review of pass 2, or misses a metric of docs/PLAN.md section 5.
- First version number: 0.1.0, set when the tasks of pass 2 are closed.
