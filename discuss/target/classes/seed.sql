-- seed data for local development
-- run after schema.sql creates the tables

-- julian's welcome post (pinned, visible)
INSERT INTO posts (path, title, body, author, ip, created_at, state, pinned, pin_order)
VALUES ('0001', 'welcome -- what this place is',
'This is my reading room. Links I find interesting, thoughts about them,
and occasionally other people join in. Read the about page for the full
philosophy. The short version: be interesting or be quiet.',
'julian', '127.0.0.1', 1738368000, 'visible', 1, 1);

-- julian's quantum coherence thread
INSERT INTO posts (path, title, url, body, author, ip, created_at, state)
VALUES ('0002', 'quantum coherence timescales in warm biological systems',
'https://arxiv.org/abs/2501.09832',
'This preprint claims 600fs coherence lifetimes in FMO at room temperature.
That number has been contentious since Engel 2007. Their methodology looks
tighter than previous attempts but I have questions about the spectral
density they used. Posting here to think through it.',
'julian', '127.0.0.1', 1740268800, 'visible');

-- julian replies to own thread
INSERT INTO posts (parent_id, path, body, author, ip, created_at, state)
VALUES (2, '0002.0001',
'The Drude-Lorentz spectral density they chose gives a reorganization
energy of ~35 cm-1. Compare with Adolphs and Renger (2006) who got
39 cm-1 from fluorescence line narrowing. Close but I think the
discrepancy matters at these timescales.',
'julian', '127.0.0.1', 1740270600, 'visible');

-- chromatic replies (gradient user)
INSERT INTO posts (parent_id, path, body, author, color1, color2, ip, created_at, state)
VALUES (3, '0002.0001.0001',
'Have you looked at the Cho group''s 2D-ES data on this? They get
shorter lifetimes with a different bath model.',
'chromatic', '#8a5a7a', '#5a7a8a', '192.168.1.50', 1740272400, 'visible');

-- julian replies to chromatic
INSERT INTO posts (parent_id, path, body, author, ip, created_at, state)
VALUES (4, '0002.0001.0001.0001',
'Yeah, Cho uses an Ohmic spectral density with exponential cutoff which
kills coherence faster. The choice of bath model basically determines
your answer, which is the whole problem with this subfield. You can get
whatever lifetime you want by picking the right spectral density.',
'julian', '127.0.0.1', 1740273300, 'visible');

-- removed comment example
INSERT INTO posts (parent_id, path, body, author, ip, created_at, state, mod_reason)
VALUES (2, '0002.0002',
'This proves consciousness is quantum!!! Penrose was right all along.',
'anon', '10.0.0.99', 1740275000, 'removed',
'this isn''t a quantum consciousness thread. stay on the physics.');

-- anon asks a question
INSERT INTO posts (parent_id, path, body, author, ip, created_at, state)
VALUES (2, '0002.0003',
'Is this related to the Gassab et al work on microtubule tryptophan networks?',
'anon', '10.0.0.100', 1740280000, 'visible');

-- julian replies
INSERT INTO posts (parent_id, path, body, author, ip, created_at, state)
VALUES (7, '0002.0003.0001',
'Different system but same fundamental question -- can quantum effects
survive decoherence at biological temperatures? The FMO complex is better
characterized experimentally. I''m working on the microtubule side
separately and the parameterization issues are worse there, which is why
I care about methodology in papers like this one.',
'julian', '127.0.0.1', 1740281000, 'visible');

-- collapsed comment
INSERT INTO posts (parent_id, path, body, author, ip, created_at, state)
VALUES (2, '0002.0004',
'Yeah I saw a youtube video about this once, pretty crazy stuff.
The universe is basically a hologram right? Quantum everything.',
'anon', '10.0.0.101', 1740283000, 'collapsed');

-- driftwood's thread (gradient user)
INSERT INTO posts (path, title, url, body, author, color1, color2, ip, created_at, state)
VALUES ('0003', 'sqlite as the universal application file format',
'https://sqlite.org/appfileformat.html',
'The SQLite team makes the case that SQLite databases should replace
custom file formats for desktop applications. The arguments are
compelling: atomic transactions, backward compatibility, single-file
portability. Every app that uses JSON config files should read this.',
'driftwood', '#7a5a3e', '#c4a24e', '192.168.1.51', 1740182400, 'visible');

-- driftwood in the quantum thread too
INSERT INTO posts (parent_id, path, url, body, author, color1, color2, ip, created_at, state)
VALUES (2, '0002.0005',
'https://www.nature.com/articles/s41567-023-02145-w',
'Tangentially related -- this Nature Physics piece from last year argues
most "quantum biology" effects are actually semiclassical. Provocative
but worth engaging with seriously.',
'driftwood', '#7a5a3e', '#c4a24e', '192.168.1.51', 1740285000, 'visible');

-- anon's yokoi thread
INSERT INTO posts (path, title, body, author, ip, created_at, state)
VALUES ('0004', 'thoughts on gunpei yokoi and lateral thinking',
'Yokoi''s "lateral thinking with withered technology" is usually cited in
gaming contexts but the principle applies everywhere. Use mature, well-
understood components in novel combinations rather than chasing the
cutting edge. The Game Boy beat the Game Gear. VHS beat Betamax. The
technology that wins is rarely the most advanced.',
'anon', '10.0.0.102', 1740096000, 'visible');

-- julian's f-zero thread
INSERT INTO posts (path, title, body, author, ip, created_at, state)
VALUES ('0005', 'f-zero gx is the best racing game ever made',
'Released in 2003 for the GameCube. Developed by Amusement Vision (Sega).
30 machines, each with unique physics. Story mode that is genuinely
brutally difficult. 60fps that never drops. A soundtrack that goes
unreasonably hard. Nothing since has matched the sense of speed and
precision. The boost mechanic -- trading health for speed -- is the
single best risk/reward system in any racing game.',
'julian', '127.0.0.1', 1730678400, 'visible');

-- julian's neuropixels thread
INSERT INTO posts (path, title, url, body, author, ip, created_at, state)
VALUES ('0006', 'neuropixels data is free and nobody is using it',
'https://allensdk.readthedocs.io/en/latest/visual_coding_neuropixels.html',
'The Allen Institute has made thousands of hours of high-density neural
recordings publicly available. Neuropixels probes recording from hundreds
of neurons simultaneously across multiple brain regions. The data quality
is extraordinary and the documentation is thorough. If you do computational
neuroscience and you''re not using this, you''re leaving free data on the table.',
'julian', '127.0.0.1', 1737158400, 'visible');

-- items in the mod queue
INSERT INTO posts (path, title, url, body, author, color1, color2, ip, created_at, state)
VALUES ('0007', 'withered technology and software longevity',
'https://permacomputing.net/withered_technology/',
'Good overview of yokoi''s philosophy applied to software design.
Relevant to the ethos of this site.',
'anon', NULL, NULL, '203.45.67.89', 1740355200, 'queued');

INSERT INTO posts (parent_id, path, body, author, ip, created_at, state)
VALUES (10, '0003.0001',
'The main argument against SQLite for app files is concurrent write
access from multiple processes. But for single-user desktop apps
that constraint rarely matters.',
'anon', '45.33.128.100', 1740355800, 'queued');

INSERT INTO posts (parent_id, path, body, author, ip, created_at, state)
VALUES (10, '0003.0002',
'BUY CRYPTO NOW visit scamsite dot com best returns guaranteed',
'anon', '45.33.128.201', 1740356000, 'queued');

-- mod log entries
INSERT INTO mod_log (action, target_id, reason, created_at)
VALUES ('approve', 2, NULL, 1740268800);
INSERT INTO mod_log (action, target_id, reason, created_at)
VALUES ('remove', 6, 'this isn''t a quantum consciousness thread. stay on the physics.', 1740275100);
INSERT INTO mod_log (action, target_id, reason, created_at)
VALUES ('collapse', 9, NULL, 1740283100);
