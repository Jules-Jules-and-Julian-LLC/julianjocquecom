/*
  JULIAN: this file is the memory of the table at vane/table.html.
  It holds two things: the rules as they stood at the start, and the log, which is every move
  anyone has made, in order. The page builds the table by replaying the log from the top.
  Nothing else is stored anywhere. If a move is not in this file, the site does not remember it.

  HOW MOVES GET IN HERE
  Play on the page. Moves made there stay in that browser (and in the room, if one is open).
  Under "Save" the page gives you those moves as text. Paste that text just above the last line
  of this file (the one that says "];"), or hand it to Claude and say "add these to the log".

  CHANGING SOMETHING BY HAND
  Every move is one { ... } block. You can fix a typo in any of them right here.
  To take a move back, delete its block. Text goes between `backticks`, so quotes inside are fine.

  THE KINDS OF MOVE
    session   a new sitting: who played, and when
    center    the card in the middle: the city's name and its three words
    round     a new round, with its Compass if it has one
    card      one card played. kind is a letter from the rules (N, L, R to begin with),
              "in" is the id of the card it sits inside, "true" is its true name
    event     something that happened to a card, the voices of the city, and what it changed.
              A change can add an image, drop one, swap one for another, or add a sentence.
    voice     one more voice of the city on an Event that was left open ("open": true)
    close     closes an open Event: what it changed, and the other side
    rule      a change to the rules from this move on. The game is meant to drift, and this
              is how a drift gets written down. "set" can change anything in VANE_RULES.
    edit      a correction to a card outside of an Event (a rename, a rewrite)
    cut       a card taken off the table, with why
    undo      takes back one earlier move

  Everything a session adds is PROPOSED until it is in the bible, same as on the play page.
*/

/* The rules as they stood before the first move. A "rule" move in the log changes these from
   that point on, so an old session still replays under the rules it was played with. */
window.VANE_RULES = {
  kinds: {
    N: { name: 'Neighborhood', inside: null, bodyLabel: 'Reputation' },
    L: { name: 'Landmark', inside: 'N', bodyLabel: 'Address' },
    R: { name: 'Resident', inside: 'L', bodyLabel: 'Who they are, and what the scene showed', pronouns: true }
  },
  trueName: { min: 2, max: 3 },
  voices: ['a question', 'an opinion', 'a consequence'],
  eventMustChange: true,
  leaveAlone: ['sector-9']
};

window.VANE_LOG = [

  /* ---------- Session 1 ---------- */
  { t: 'session', n: 1, date: '2026-12-14', players: ['Paper', 'Street', 'Silt', 'Edge'],
    note: `Claude, alone, at four seats.` },
  { t: 'center', title: 'VANE', words: ['heavy', 'precise', 'warm'] },

  { t: 'round', name: 'Foundation' },

  { t: 'card', kind: 'N', id: 'triplicate', by: 'Paper', title: 'Triplicate',
    body: `The Ministry's own ground, and the lunch counters, stationers and boarding houses that live off it. Everyone here works for the Ministry or sells it something. Nobody is from here. The rest of the city thinks Triplicate is dull and says so: fondly in Era 1, carefully in Era 2.`,
    true: [`carbon on every thumb`, `a pneumatic thunk under the pavement`, `the same sandwich on the same day`],
    note: `play. Already here in the bible, not carded: Room 304, and the Historical Reconciliation sub-basement.` },

  { t: 'card', kind: 'N', id: 'the-lid', by: 'Street', title: 'The Lid',
    body: `The residential district over the Municipal Hydro-Cistern. Families, front steps, Fixers' houses that never creak. A good place to raise a child, and its people know it. Nobody thinks about the lake. The rest of the city calls it smug.`,
    true: [`hot water that never cools`, `a hum under the floorboards you stop hearing in the second week`, `front steps scrubbed white`],
    note: `The district, the solid houses and the hot water are the bible's (PROPOSED there). The title and the rest are play. Era 1 as pictured. Already here in the bible, not carded: the Hydro-Cistern, underneath.` },

  { t: 'card', kind: 'N', id: 'sector-9', by: 'Silt', title: 'Sector 9',
    body: `An abandoned industrial dead end, where a few tenants still file noise complaints. Whatever is wrong with it has always fitted on a form.`,
    true: [`soot hanging inches off the brick`, `corners that soften at the edge of your eye`, `a cat that isn't bothered`],
    note: `bible. The reputation and all three images are from it. It has no title but the number. Nothing was nested here and nothing happened to it. Already here in the bible, not carded: the sanctuary, below.` },

  { t: 'card', kind: 'N', id: 'the-slips', by: 'Edge', title: 'The Slips',
    body: `The docks, on the delta side. River people: damp, close-mouthed, and they eat a lot of fish. They look at the fog of the outside every working day and go to work anyway, and they think that makes them the only adults in Vane. The dry neighborhoods think they are half gone already.`,
    true: [`rope that never dries`, `a horizon the pink-purple of a new bruise`, `gulls arguing`],
    note: `The docks, the delta and the fog are the bible's. The title and the people are play.` },

  { t: 'round', name: 'Round 1', compass: 'the weather', by: 'Paper' },

  { t: 'card', kind: 'L', id: 'forecast-desk', in: 'triplicate', by: 'Paper', title: 'The Forecast Desk',
    body: `Top floor, the one office whose window opens.`,
    true: [`a window propped open with a ledger`, `tomorrow, set in lead by four o'clock`, `one word, most days`],
    note: `play, Era 2. Leans on the last line of Novella 2's memo, "the weather tomorrow will be overcast" (PROPOSED wording there).` },

  { t: 'card', kind: 'N', id: 'the-long-noon', by: 'Street', title: 'The Long Noon',
    body: `The Agri-Sectors: walled warehouse districts under municipal sunlamps, where agricultural clerks watch the wheat until it is ripe. No weather gets in. The city thinks the watchers are simple and well fed. The watchers think the city would starve without the dullest job in it.`,
    true: [`a noon that doesn't move`, `wheat that grows while it is watched`, `chicory on everyone's breath`],
    note: `The Agri-Sectors, the sunlamps, the watching, the wheat and the chicory are the bible's (PROPOSED there). The title and the reputation are play. Era 1 in the bible. Era 2's farming isn't described there and isn't described here.` },

  { t: 'card', kind: 'R', id: 'tomorrow', in: 'forecast-desk', by: 'Silt', title: 'Tomorrow', pronouns: 'she',
    body: `The clerk who writes the forecast. Three o'clock at the open window. She doesn't look at the sky. She looks at the street: how fast people are walking, how many carry umbrellas, whether the lunch-counter line is talking. Then she writes one word. It has been "overcast" for eleven years and she has been right every day. She suspects she is the reason, and is a little vain about it.`,
    true: [`a pencil behind her ear that she never uses`, `her eyes on the street, never the sky`, `"overcast", in her hand`],
    note: `play, Era 2.` },

  { t: 'card', kind: 'L', id: 'swatch-house', in: 'the-slips', by: 'Edge', title: 'The Swatch House',
    body: `The end of the last pier, with its door on the wrong side, facing out.`,
    true: [`color cards from blush to violet, held at arm's length`, `a logbook with three columns: pinker, purpler, same`, `a stove that is never let go out`],
    note: `play. Brushes a GAP: the Ministry division that watches the fog. Its name is left blank. The color cards are one candidate for its method.` },

  { t: 'event', id: 'fair', on: 'forecast-desk', by: 'Paper', title: 'The day it said fair',
    one: `A compositor's slip put FAIR on tomorrow's sheet. In the neighborhoods that take the sheet, it was.`,
    voices: [
      { by: 'Street', as: 'a consequence', text: `washing went out on every line in the Lid for the first time that season. By evening the sheets were gray again and nobody took it personally.` },
      { by: 'Silt', as: 'a question', text: `if one wrong word can clear the sky, what are all the right ones doing?` },
      { by: 'Edge', as: 'an opinion', text: `on the Slips they say it was never fair, only fog with the sun behind it, and that the dry neighborhoods will believe anything in print.` },
      { by: 'Paper', as: 'last', text: `the sheet is now proofread twice. Nobody was disciplined. The compositor got a pamphlet about rest.` }
    ],
    changes: [
      { card: 'forecast-desk', add: [`a proof read twice`] },
      { card: 'tomorrow', add: [`the one day it said fair`] }
    ],
    changed: `The Forecast Desk gained "a proof read twice". Tomorrow gained "the one day it said fair".`,
    other: `The next week three blocks tried for a fair Saturday on purpose. They got hail.`,
    note: `Compass: the weather. Weather as civic mood, outside Ministry control, is LOCKED. That print can tip it by accident and never on purpose is play.` },

  { t: 'round', name: 'Round 2', compass: 'being thought of', by: 'Street' },

  { t: 'card', kind: 'L', id: 'sitting-house', in: 'the-lid', by: 'Street', title: 'The Sitting House',
    body: `The row house with every lamp lit at four in the morning.`,
    true: [`three things on a card, pinned at eye level by each bed`, `a kettle that has always just boiled`, `a chair pulled up close, still warm`],
    note: `play. Built on "you stay alive as long as someone is thinking of you" (LOCKED) and on death as a negotiated un-thinking (PROPOSED).` },

  { t: 'card', kind: 'R', id: 'night-sitter', in: 'sitting-house', by: 'Silt', title: 'The Night Sitter', pronouns: 'he',
    body: `Families pay him to keep their people in mind overnight, so the families can sleep. Four in the morning, eleven beds. He goes down the corridor in his head the way other people count sheep. For each bed the family has given him three things. Never the name, because a name slides off. Three things you could smell or hold. A family comes in to say they would like to stop. He doesn't argue and he doesn't console. He asks which of the three to let go of first. He is good at the job because there isn't much of his own in his head, and he repeats everybody's three things at the bar.`,
    true: [`a head with room in it`, `other people's grandmothers, told at the bar`, `"which one first?"`],
    note: `play.` },

  { t: 'card', kind: 'N', id: 'the-marquee', by: 'Edge', title: 'The Marquee',
    body: `Theaters, the broadcast house, autograph hounds at the curb. People come here to look and to be looked at. The rest of the city thinks Marquee people are vain and, more quietly, that they don't age right. Marquee people think of themselves as public works.`,
    true: [`faces half a second behind their own expressions`, `bulbs changed before they can fail`, `applause through a wall`],
    note: `play. Fame as immortality is a LOCKED rule in the bible, and the strained, out-of-step aging is written beside it. The Ministry pinning sectors in place with celebrities is PROPOSED there.` },

  { t: 'card', kind: 'L', id: 'hour-booth', in: 'the-marquee', by: 'Paper', title: 'The Hour Booth',
    body: `Second floor of the broadcast house, behind two doors and a red bulb.`,
    true: [`a red bulb`, `a glass of water with a saucer on it`, `the same few words, on the hour`],
    note: `play.` },

  { t: 'event', id: 'put-down', on: 'night-sitter', by: 'Street', title: `The one he couldn't put down`,
    one: `A family asked to stop, and the Sitter found he couldn't. The third thing wouldn't go.`,
    voices: [
      { by: 'Silt', as: 'a question', text: `who was it, exactly, that wasn't ready?` },
      { by: 'Edge', as: 'a consequence', text: `he had told her third thing at the bar, so by then it wasn't only him. The Lid took him drinking for a week on the family's account, and went along.` },
      { by: 'Paper', as: 'an opinion', text: `there is no form for this, and the Ministry's view is that it did not need one.` },
      { by: 'Street', as: 'last', text: `she went on the Sunday. He doesn't remember the week, and has been told not to ask.` }
    ],
    changes: [
      { card: 'sitting-house', swap: [`three things on a card, pinned at eye level by each bed`, `two things on a card, pinned at eye level by each bed`] },
      { card: 'night-sitter', drop: [`other people's grandmothers, told at the bar`], add: [`a week he doesn't have`] }
    ],
    changed: `The Sitting House now gives a sitter two things and leaves the third with the family; its card used to say "three things". The Night Sitter lost "other people's grandmothers, told at the bar" and gained "a week he doesn't have".`,
    other: `The family held the funeral. Some of them say the last person to grieve her was a stranger who had to be got drunk to manage it, and they have not forgiven him for either part.`,
    note: `Compass: being thought of.` },

  { t: 'round', name: 'Round 3', compass: 'animals', by: 'Silt' },

  { t: 'card', kind: 'N', id: 'the-comma', by: 'Silt', title: 'The Comma',
    body: `Sector 6 on the forms. It is the example in the lecture every new clerk sits through: miss a comma on Form 40-B and Sector 6 dissolves. People here grow up knowing they are somebody's hypothetical, and it has made them patient and hard to impress. Tired blocks, held up by strays. Nobody shoos a cat in the Comma.`,
    true: [`a saucer on every stoop`, `pigeons along the cornice like rivets`, `the pause before the rest of the sentence`],
    note: `Sector 6 and the comma are one line of flavor in the bible. Animals as anchors is LOCKED; the superstition about strays is PROPOSED there. The title, the lecture and the people are play.` },

  { t: 'card', kind: 'L', id: 'lending-kennel', in: 'the-comma', by: 'Edge', title: 'The Lending Kennel',
    body: `The old stables behind the wash-house. You borrow a dog for the week your walls feel thin. On the Ministry's books it is vermin containment.`,
    true: [`a ledger of dogs out on loan, kept in pencil`, `wet fur and coal-tar soap`, `a mastiff asleep across the doorway, who is the door`],
    note: `play. "A guard dog keeps your home more stable" is LOCKED. "Unofficial vermin containment" is the desk neighbor's phrase in the bible; here it is the filing category.` },

  { t: 'card', kind: 'R', id: 'matchmaker', in: 'lending-kennel', by: 'Paper', title: 'The Matchmaker', pronouns: 'she',
    body: `She keeps the kennel and decides which dog goes to which house. A man comes in and asks for the biggest dog they have. She asks which room the trouble is in before she asks what the trouble is. It's the nursery. She doesn't give him the mastiff. She gives him an old spaniel who has slept under six cribs, and tells him the fee and the late fee. A terrier for a draft, a mastiff for a marriage, the blind hound for a house where someone has died. She likes the dogs better than the borrowers and it shows.`,
    true: [`dog hair on a black coat`, `"which room?"`, `late fees, collected with pleasure`],
    note: `play. The Ministry's way with a newborn is Baseline Visitors reading ledgers aloud (PROPOSED in the bible). This is the street's way.` },

  { t: 'card', kind: 'L', id: 'eel-tanks', in: 'the-slips', by: 'Street', title: 'The Eel Tanks',
    body: `Under the fish stalls, down the steps that are always wet. You bring the thing you want finished with: a letter, a photograph, a page. It goes to the eels. Next season somebody eats the eel. On the Slips they say what's eaten is over.`,
    true: [`black water that boils when the lid comes off`, `paper going soft, then going`, `a price by weight and no questions`],
    note: `play. Built on "eating erases information" (LOCKED): once a thing is digested there is nothing left to patch. The trade in it is new.` },

  { t: 'event', id: 'door-died', on: 'lending-kennel', by: 'Silt', title: 'The door died',
    one: `The mastiff who was the Kennel's door died in his sleep, across the doorway, where he had been for nine years.`,
    voices: [
      { by: 'Edge', as: 'a consequence', text: `for a month afterwards everyone who came in stepped high over him. The doorway held.` },
      { by: 'Paper', as: 'an opinion', text: `the containment return has a box for "deceased" and a box for "effective", and you may tick only one.` },
      { by: 'Street', as: 'a question', text: `does it count, if it's a dog?` },
      { by: 'Silt', as: 'last', text: `the Matchmaker put a puppy in the doorway. The puppy would not stay. People stepped over the place anyway.` }
    ],
    changes: [
      { card: 'lending-kennel', swap: [`a mastiff asleep across the doorway, who is the door`, `a doorway everyone steps high over`] }
    ],
    changed: `The Kennel's card used to say "a mastiff asleep across the doorway, who is the door". Now it says "a doorway everyone steps high over".`,
    other: `The Matchmaker says it is sentimental rot, and that a habit is a poor thing to hang a door on. She steps over it too.`,
    note: `Compass: animals. The sleeping mastiff as a rivet is PROPOSED in the bible.` },

  { t: 'round', name: 'Round 4', compass: 'corners', by: 'Edge' },

  { t: 'card', kind: 'L', id: 'silos', in: 'the-long-noon', by: 'Edge', title: 'The Silos',
    body: `Against the far wall of the Long Noon, where the lamps stop. The only round walls the Ministry ever poured. Grain pushes outward, and a square bin splits.`,
    true: [`a curve where the eye wants a corner`, `grain running like sand in a glass`, `nobody eats lunch in its shadow`],
    note: `play. Right angles as the city's anchors is LOCKED. This is the one place they lost the argument.` },

  { t: 'card', kind: 'L', id: 'truck-barn', in: 'the-comma', by: 'Paper', title: 'The Truck Barn',
    body: `The old trolley barn, doors never shut. The Municipal Patch Crew parks here. At the back is the Cage, where the gear is signed out on a clipboard on a chain.

On the Cage's shelves, as candidates for Vance's trunk:
- The issue teapot. Brew a pot in a kitchen that has forgotten it is one.
- Sandbags filled on a steadier street. Ballast you can borrow.
- Yesterday's newspaper and a bucket of paste. Paper a soft wall with something everyone has already read.
- A spirit level filled with river water. It knows which way is down around here.
- Doorstops stamped with the date. For a door that keeps opening onto a different year.`,
    true: [`trucks parked nose out`, `ballast vests on pegs, like a cloakroom for heavy people`, `tuning forks racked by pitch`],
    note: `play, Era 1. The Patch Crew, the vests and the forks are the bible's. That the trunk holds many tools is LOCKED. These five are play.` },

  { t: 'card', kind: 'R', id: 'stores', in: 'truck-barn', by: 'Street', title: 'Stores', pronouns: 'she',
    body: `She signs the gear out of the Cage and, in theory, back in. A retired Fixer. Her knees went to concrete, so now she sits. A young crew asks for a Screw on a job that wants a Nail. She gives them the teapot and a look. She remembers every call by the tool that came back bent, keeps the good forks for the crews she likes, and has never been wrong about who will lose a vest.`,
    true: [`chalk to the elbow`, `a chair nobody else could lift`, `the good forks, kept back`],
    note: `play, Era 1. Fixers calcifying is PROPOSED in the bible. "Golem" is the word nobody says to her face.` },

  { t: 'card', kind: 'L', id: 'clerks-baths', in: 'triplicate', by: 'Silt', title: `The Clerks' Baths`,
    body: `Below the street, a block from the Ministry. Follow the smell of wet wool. This is where Triplicate goes to sweat. Everyone's pulse is up and everyone's edges are soft, so nobody's stand out.`,
    true: [`steam that takes the corners off everything equally`, `towels stamped with a form number`, `the one hour nobody is holding anything up`],
    note: `play, Era 2. Silt-Drinkers who fake their administrative existence and fade a little below the thresholds are PROPOSED in the bible. This is a room where that would be easy. Nobody in it is a villain or a recruiter.` },

  { t: 'event', id: 'square-one', on: 'silos', by: 'Edge', title: 'The square one',
    one: `A committee had one silo poured again, square. It was filled on a Monday and split at the corners on the Tuesday.`,
    voices: [
      { by: 'Paper', as: 'an opinion', text: `the minute records that the square bin performed to specification until it was filled.` },
      { by: 'Street', as: 'a consequence', text: `bread was short for two weeks. In the bakers' line, for the first time, people talked about where wheat comes from.` },
      { by: 'Silt', as: 'a question', text: `if the grain can say no, what else can?` },
      { by: 'Edge', as: 'last', text: `they poured the next one round and painted corners on it.` }
    ],
    changes: [
      { card: 'silos', add: [`corners painted on a curve`] },
      { card: 'the-long-noon', bodyAdd: `Since the square one, they have something to be proud of.` }
    ],
    changed: `The Silos gained "corners painted on a curve". The Long Noon's reputation gained its last sentence.`,
    other: `The watchers will tell you there was never a square one. It was full on Monday and round on Tuesday, and anyone who remembers corners has been staring too long. The paint is still there.`,
    note: `Compass: corners. The other side is the Ministry's patch, a few days after the fact, with the paint as its scar. It reads either way: the grain won, or the watchers were too sure a square bin splits.` },

  { t: 'round', name: 'Final round' },

  { t: 'card', kind: 'R', id: 'the-hour', in: 'hour-booth', by: 'Paper', title: 'The Hour', pronouns: 'he',
    body: `He reads the time on the radio, every hour, live. The whole city sets its watches by him, so the whole city has his voice in mind twenty-four times a day. Nobody has his face in mind at all. The voice hasn't aged since his first week, and the rest of him has. In the corridor nobody knows him until he opens his mouth. He is vain about the voice and unkind to the understudy, who has been waiting a very long time. He corrects strangers' watches.`,
    true: [`a young man's voice out of an old man's coat`, `a face nobody could pick out`, `your watch, corrected`],
    note: `play. The bible's "public perception wins over the private self", read narrowly: the public only perceives the voice.` },

  { t: 'card', kind: 'L', id: 'lying-in', in: 'the-lid', by: 'Street', title: 'The Lying-In',
    body: `The house whose doorstep is worn on one side, from people waiting.`,
    true: [`a hallway of people being sure, out loud`, `a woman knitting in the corner, because nobody knits at a tragedy`, `boots lined up at the door, a pair for every voice`],
    note: `play. Brushes a GAP: the religious side of birth. That belief decides the delivery, and that there is chanting, are LOCKED. Who chants, what they chant and what the religion is are not touched. The knitter is the new thing: an artifice of calm.` },

  { t: 'card', kind: 'R', id: 'thursday', in: 'clerks-baths', by: 'Silt', title: 'Thursday', pronouns: 'he',
    body: `A senior clerk, and a Silt-Drinker with a desk, a pension and a perfect attendance record. Same bench, same forty minutes, every Thursday. He looks at one tile until the grout goes soft, and stops before anyone could say it had. Then towel, tie, desk. The attendants think he is the most rested man in the Ministry and keep asking for his secret. He tells them the truth: he stops holding the bench up. They laugh every time.`,
    true: [`grout gone soft where he looks`, `forty minutes`, `the truth, taken as a joke`],
    note: `play, Era 2.` },

  { t: 'event', id: 'no-card', on: 'swatch-house', by: 'Edge', title: `A color that isn't in the box`,
    one: `One morning the watcher held every card up to the fog and none of them matched.`,
    voices: [
      { by: 'Edge', as: 'last', text: `it was logged as "same".` }
    ],
    changes: [
      { card: 'swatch-house', swap: [`a logbook with three columns: pinker, purpler, same`, `a logbook with four columns: pinker, purpler, same, and one with no heading`] }
    ],
    changed: `The logbook had three columns. Somebody has ruled a fourth and not headed it.`,
    other: `On the Slips they shrugged. They have seen it that color before, they say, and didn't write it down then either.`,
    note: `Final round, so one voice. A mystery left on purpose. It sits next to two GAPs, the later Worldquakes and the quake rift, and answers neither.` },

  /* ---------- New moves go above this line ---------- */
];
