# <img src="docs/art/window-diary-logo.svg" alt="" width="46" height="46" align="center"> Window Diary

Window Diary 0.24.1 is an offline, single-player C++20 game about Eli Mercer's time in custody. At admission, type a sentence of **1 to 9,999 game days**, pack from the items available at the current access level, and choose **Begin Sentence**. A standard sentence can end in victory by release or escape. Switch on **Death sentence** to make escape the only victory. Illness, sustained neglect and an escape attempt can end in death.

<p align="center">
  <img src="docs/art/window-diary-poster.png" alt="Window Diary poster showing Eli writing beside a sunlit barred window" width="760">
</p>

## Technology stack

- **C++20** for the simulation, save replay, and game logic.
- **Vulkan 1.2 and GLSL/SPIR-V** for the renderer, lighting, shadows, and custom UI. The tutorial is animated in-engine.
- **GLFW 3.4.0** for desktop windows and input, and **SDL3** for optional playback.
- **CMake 3.25+ and Ninja** for builds, with **CTest** for deterministic simulation and replay tests.
- **Git LFS** for the prebuilt voice bank. The project runs offline after the assets are downloaded.

## Run the Linux build

Extract the archive and run the executable from the extracted directory.

```sh
./window_diary
```

The Linux x86-64 bundle was built on Ubuntu 26.04. It includes the tested GLFW 3.4.0, SDL 3.4.2 and Vulkan loader 1.4.341 runtime libraries, all SPIR-V shaders, the font atlas, the English voice bank and third-party notices. It uses a system Vulkan 1.2+ driver and the system's desktop, C and C++ runtime libraries. Mesa llvmpipe can render in software. The game runs offline.

## Play

- Choose **Watch tutorial** at intake for an animated orientation about daily care, the timetable, meals, meeting residents, work, shopping, and the infirmary. Use the television's physical-style buttons to pause, rewind or fast-forward, and drag the on-screen bar to any point. Repeated presses cycle through 2×, 4× and 8×. **Space** pauses or plays, **Left / Right** skip ten seconds, and **Home / End** go to the ends of the tape. The sentence starts after you close the tutorial and choose **Begin Sentence**.
- Hover over a dot to open its actions. Move into the menu to choose an action. Scroll long menus with the wheel, trackpad, arrow keys or scrollbar. Click a dot to keep its menu open, and press **Esc** to dismiss it. Eli's dot offers walking, stretching and stopping his current cell activity.
- Choose activities while Eli is busy to add them to his queue, or pause to plan ahead. Hover over Eli to see the order, stop the current activity, or remove an upcoming one. Stopping the current activity leaves the queue in place. Cell activities wait for Eli to return. Public orders are skipped when the service closes or Eli leaves. Items are checked when the activity starts.
- Use the physical room fittings for the window, radio, reading lamp, blanket, curtain, fan, heater and ceiling light. The wall timetable opens the schedule, **Open locker** brings up the inventory tabs, and the cell door leads to open venues. **Session** contains save, load, the event log, controls, sound and the motion setting.
- A day lasts **16 real minutes at 1×**. The **1×, 2×, 4× and 16×** buttons adjust the clock. At 16× a day lasts one real minute. **Space** pauses. The **1**, **2** and **4** keys also change speed.
- Pop-ups such as the locker, conversation topics, and canteen menus pause the clock until you close them. Hovering over a scene dot keeps time running. A manual pause stays in effect after you close a pop-up.
- Right-drag to orbit, scroll over the room to zoom, press **C** for close-up and **R** to reset. The **Reduce motion** and **Sound** switches control presentation. Sound appears when a playback device is available.
- **Tab / Enter** navigate controls. In the sentence field, type digits, use **Ctrl+A** to replace the number and **Backspace** to edit. **L** opens the log, **F1** shows controls and **~** opens the developer console. Scroll reports with the wheel or arrow keys.
- **Ctrl+S / Ctrl+O** open the save and load browsers. **F12** saves a frame. **Save report** exports the closing report and chronological log. **New Sentence** returns to intake.

### Unlock activities and supplies

New sentences start with essential care, reading and walking. A first admission offers a photo, pocket comb and apples, with room for two items. Open **Progress** to see the next scheduled opening.

| Access | Time served in this sentence |
|---|---|
| Settled routine | 1 hour 30 minutes |
| Extended activities | 6 hours |
| Trusted assignments | 12 hours |
| Full timetable | 25 hours |

The highest tier is retained in `admission.wd` for later intake. The intake list grows to twelve personal items and room for four. The timetable starts fresh each sentence.

### Shop and cell upgrades

Check **Timetable** for the shop hours. Choose **Walk to Prison shop** from a door dot during the posted hours, then hover over the shop counter to browse. The shop closes automatically at the posted time.

The counter has **Property**, **Supplies**, **Upgrades**, **Permits**, **Shifts** and **Counter** tabs. Choose **Deliver to cell** or **Take in inventory** before buying a portable item. Supplies include soap, toothpaste, paper, floss, socks, detergent, cloths, polish and thread. The jail issues basic quantities at admission and replenishes them at midnight. Paid restocks add two units.

There are 21 cell fittings. Cheap fixtures such as 2-credit hooks, a padded stool, and a rug improve the daily routine. The chess set, record player, cassette deck, coffee station, model bench, and television open new activities. A 45-credit air purifier helps ventilation, and 102-credit panels improve quiet. Paid fittings and locker expansions stay pending until the installation crew completes the work. Orders placed after the morning forms can appear on the following work notice.

### Carrying and storage

Open the locker and select **Move items**, or choose **Inventory** on Eli's dot. Hover over an item's icon or row to read its description below the list. Drag to move one unit or hold **Shift** while dragging to move as many copies as fit. The panel also offers **Move one** and **Move stack** for keyboard and click use. Each pane shows current load and available capacity. Eli's inventory shares its carrying limit with his outing pack. The cell locker starts at 30 kg and the team locker starts at 17.5 kg. Order shelves for either locker from **Upgrades** at the shop. The team locker uses the same transfer panel when today's ledger is open.

Eli grows harder to satisfy over a long sentence. The **Progress** panel shows his current expectations. Familiar activities restore less novelty, focus, or comfort, so investing in new activities and the room helps keep his mood steady. Food, water, rest, and warmth continue to matter at every tier.

### Death sentence

The **Death sentence** switch is off by default. Turn it on at intake to set an execution date using the typed number of days. Admission is at 08:00. A one-day sentence therefore expires at 08:00 on Day 2. A countdown stays visible during play, and the duty desk announces one hour and fifteen minutes remaining.

Eli must finish a successful jailbreak **before** the deadline. Starting a bid is insufficient. If he is still alive in custody at expiry, officers escort him down the corridor. The scene fades at the final door and the duty desk issues its report. A failed bid or voluntary return leaves the execution date fixed and starts the normal cooldown. Illness or a fatal escape can still end the sentence earlier. Saving and reloading preserves the order and the exact time remaining.

### Care and property

Free meals, soups and desserts are served at the dining hall during posted service windows. Plain water is available at the cell table. Apples, oats, tea and purchases for later are stored under **Food & drink** in the locker. The simulation balances food around three standard meals and hydration around seven cups of water per day. Soup restores more hydration than food and also warms Eli. Laundry cleans clothes while costing some stamina, and reading helps learning while tiring his eyes. Soup, sleep, exercise and different jobs change that balance. Digestion and fluid intake fill separate bowel and bladder reservoirs. A visit can result in urine, stool, both, or neither. The outcome appears in the room and Event Log.

Sleep length follows fatigue and the time of day. It can last several hours. An alert Eli may lie awake instead, and the log records awake rest separately. A nap takes minutes. Eating and drinking take longer when Eli needs more, and he can decline when full. A short sip, a longer drink, or soup are separate choices. Voluntary walks remain available when his movement need is satisfied.

Cell activities include cleaning the mirror or cup, turning the mattress, hanging the towel, stretching fingers, cooling the face, soaking feet, practising balance, watching clouds, reading aloud, folding paper, copying a poem, and sharing a few words at the door. The full catalogue contains 122 actions including work and individual switch positions.

The property desk offers a family photo, sketchbook, puzzle book, study primer, harmonica, sewing kit, comb, spare overshirt, tea, balm, apples and oats. Choose from available items within the current intake allowance. Visit the **Shop** during opening hours to buy additional items with earned credits. Purchased consumables come in pairs. Permanent items unlock activities or wardrobe choices.

### Object-based care

Eli walks to the relevant part of the cell before starting direct care. Packed food, apples and oats are eaten at the cell table. The dining hall has its own queue, benches and eating animation. A served portion is charged when it is put out. The game registers each bite and its benefit as it happens, including partial portions when care is interrupted. Face and hand washing use the basin, moving tap and towel. The toilet has distinct sitting and flushing stages. The sink and toilet records keep separate outcomes. At the wardrobe he lifts a folded shirt, puts it on, and moves the former garment to the hamper.

The camera moves closer during direct care with automatic framing enabled. The selected speed is temporarily capped at 2× while Eli walks to or uses these fixtures so short actions remain visible. Manual camera control and the Reduce motion switch still apply.

### Activity animation and room descriptions

Eli travels to the mattress, table, writing desk, book shelf, washbasin, shower, floor mat, exercise wall, radiator, window, clock, or door as appropriate. At the bed he settles onto the pillow and draws the quilt up for sleep. At the desk he opens a book and turns pages, or uses the materials for the chosen activity. Floor exercises include shifts of body weight, squats, stretches, balancing, and wall push-ups. Jobs use separate motions for handling their tools and stock at the workshop bench.

When nobody has a line of dialogue, the subtitle strip describes the current activity or conditions around Eli. Light and weather, window and fixture settings, work, the corridor, sleep, and medical visits supply different observations. With the reading lamp and ceiling light off, sleep restores more energy. Radio programmes lose their novelty as they repeat. Leave the radio off for a while to regain that benefit. Need dialogue follows urgency. Eli also has voiced reactions to improving mood, growing distress, severe crisis, theft, and returning from confinement.

### Health reports

Choose **Ask for an emergency doctor** at a door. An unjustified call can lead to a warning or a fine. Visit the **Infirmary** from an open public or cell door for a routine examination between 08:00 and 20:00. The clinician can offer bedside care, an injection or surgery when indicated. The locker files written findings under **Clinic reports**. Select a report to read or discard it. Ask for another person’s report through their own dot. A patient may decline to share. A third party can share a copy if they received one with permission.

### The daily timetable

Select **Begin Sentence** to generate the first timetable. Hover over the sheet on the cell wall and choose **Read the timetable**. The entries run in time order. The morning forms appear on the same sheet. The duty notice arrives between **22:00 and 22:54** and the job decisions appear before midnight. The timetable pauses game time while you read it.

The shop usually opens on three to five days each week. The common area usually opens on three or four days. The dining hall usually runs two or three meal services. One-service days are less common. Severe shortages or closures can interrupt service. Open venues appear in the door menu. You can walk directly between open venues through the corridor. Emergency closures can interrupt a service or shift that has already started and suspend remaining movements for the day.

### Meals and recreation

Visit the **Dining hall** during service and choose **Join the meal line** at the counter. Eli walks into the line and waits with the other residents. The menu opens at his turn. Choose a main, a soup and a dessert on one tray, then choose a free table dot and carry it there. After eating, return to the counter for paid takeaway while service is open. Choose delivery to the locker's **Food & drink** tab or carry the takeaway and eat it from Eli's inventory. Stock is shared with the other residents, and the canteen restocking crew replenishes it before service. The bottom strip shows which public venues are open.

The 32 dishes include combinations of grains, proteins, vegetables and fruit. Eli gets tired of individual dishes and familiar ingredients and begins to miss them again after time away. Listen for what he feels like eating. Sending a letter home costs one credit.

In the dining hall and common area, hover over a resident’s dot to talk or exchange tips. The common area also has a ball game. Residents differ in temperament and may help Eli unwind, insult him or start a conflict. Eli can file an incident report with the warden and may get a stolen item back. Residents' supplies, wellbeing and earnings are simulated, along with the prison's inventory, payroll and deliveries.

### Conversations, trading and private meetings

Hover over a resident or warden in a public venue or workshop to talk, ask about information, trade, or invite them to meet in private. People develop their own opinions of Eli. A useful gift, fair price or credible answer can build trust. An empty promise, a bad estimate or an unreasonable offer can undermine it. A person's willingness to part with food or entertainment depends on what they have and what they need.

During a conversation choose **Trade**. Browse each person's stock and use **Add** or **Remove** to build each slip. You can put several garments, multiple copies of an item and credits on either side. Each garment and field find keeps its condition. Propose the trade to hear the other person's terms. They may ask for extra goods or credits, offer less cash, or keep something they need. Read both revised slips before choosing **Accept counteroffer**, or choose **Decline and revise** to return to your original offer. Only an agreed exchange moves goods or credits.

In the dining hall and common area, a resident or officer may walk over with an offer of their own. They choose what to ask for from their needs and what to pay from their own possessions. They can ask for something Eli does not own. The clock pauses when their slips open. Choose **Accept offer**, **Decline trade**, or **Make a counteroffer** to edit both slips. The caller can accept the revision, turn it down or suggest different terms.

Choose **Got a minute to chat?** on the conversation topics screen. Pick a subject and answer in Eli's own words. A considerate exchange can earn a little trust with that person. Personal questions take familiarity, and talking about food or work can land badly at the wrong moment. Someone who asks for quiet remembers that boundary. You can leave politely, or keep pushing and risk a confrontation. Repeating a topic immediately gives no extra reputation.

Move freely through the galleries with **WASD** or the arrow keys. Hold **Shift** to sprint and signal the crew to run. Ease off to recover stamina. The green, amber and red signs mark visiting hours, last call and restricted access. The crew row below Eli’s TV shows up to three teammates at a time. Scroll over it to see the rest of the crew, including when a resident leads the outing. **Help** explains the chart, patrols and grounds rules. Gym and cell equipment training improve endurance, recovery, and carrying capacity.

Open **Outing pack** from Eli's inventory before leaving to pack food and tools. Use **Pack** during an outing to check weight, eat a ration, see carried items, or discard a find. Select a teammate’s portrait to open their inventory. Residents use their own supplies and issued equipment. Heavy loads slow movement, and a find stays on the floor when the carrier has no room for it.

Each sentence has three persistent district layouts. Longer sentences may post a passage renovation as a repair assignment. New connections and fixtures take effect when work finishes. Participants receive the changed section of the chart. Other residents and officers learn small parts from their own visits. Ask under **Information** for a free sketch or offer three credits for more notes. **Close** on a haul leaves the exact remaining goods undivided. Use the cell locker's **Divide the pending haul** to finish later.

Ask for estimates about residents, wardens, stores and recent movements. Some people refuse or ask for payment in credits or an item. Paying can improve reliability. Residents can ask Eli for his own estimate and may compare it with another source. He can answer for free, ask for credits or request an item. The duty log preserves the wording of estimates Eli receives.

Meet privately from the dining hall or recreation area. The person can decline. When someone suggests a meeting, the reason they give can conceal their motive. An altercation can harm Eli, affect how people treat him and trigger discipline. Fatal incidents can extend the sentence or lead to a capital ruling.

Choose **Offer property for sale** at the cell locker to send an asking price for a belonging or fitting. The sale clears only when a resident accepts and can pay. Personal trades cover food, toiletries, writing supplies, books, hobby items and work vouchers.

### Wardrobe, showers and waste

Open the locker and choose **Wardrobe**, or use the laundry bucket marker to go straight there. Eli starts with an issue outfit and spares. Use clean socks from the wardrobe when the activity is available. Change out of a piece before sending it for washing. The laundry crew takes queued clothes on its scheduled run and returns them clean. The shop sells shirts, trousers and shoes. Cleaner, better-made clothes help Eli feel more settled and can affect a first impression.

The shower block usually opens two or three times a week. Check the wall timetable before going. The shower dot offers a water-only rinse, soap, body wash, or shampoo. All three products are separate items in the locker. Choosing a product uses one portion. A water-only rinse keeps the supplies for later. Some sessions have a maintenance shift beforehand.

Rubbish from meals and other activities collects in the cell. Click the bin to put it away. If the bin is full or away with the crew, hold the waste or leave it on the floor. The longer a mess sits there, the more it affects Eli's mood and distress. The waste crew collects and empties the bins on the posted rota. A bladder accident in the cell leaves a spill to clean. An accident in public can result in a minor penalty.

### Paid work

An officer goes door to door in the morning registration window to collect applications for the following day. When the officer reaches Eli, the application opens automatically and time pauses while the officer waits. Review shift times, duties and preferred qualifications, then tick the assignments to apply for. The form's **Skills and experience** tab uses descriptions of current ability and completed work across each work family. File the form or close it to let the officer move on. If Eli is away, the officer can return before registration closes. The wall timetable also opens the form during the registration window. The duty desk ranks the pool before midnight. An application stays pending until the decision is posted. The duty desk allows each prisoner up to two or three applications on most days, depending on the number of jobs and places. Each assignment has its own quota. Eli can receive several shifts if their hours fit. A shift can take him away from a meal or another opening.

Successful shifts build experience and skill across related assignments. An incomplete shift can reduce current skill. A specialist job tends to favour stronger candidates. Officers can sponsor applicants. Ask an officer or a resident for information about a selected work pool from their dot. Residents get their estimates from officers, so an estimate can be out of date. Priority chits from the shop can sponsor an application. Approved shifts need separate time windows.

Each venue can post several distinct assignments. The shop can need stockroom workers, a closing cleaner, or later an experienced inventory auditor. The canteen can need preparation, restocking, and a separate sanitation crew. Installation work comes from paid orders for Eli or other residents. Equipment calibration and accounts reconciliation turn up later and favour developed skills and a record of completed work. Compare their duties, times, preferred qualifications and pay on the usual morning form.

Pay follows the work accepted before the deadline. Individual signatures count in the bindery, and other workshops pay by accepted batch. Corrections reduce pay. Finishing all three batches also earns an item. The clocks, windows and work lights follow the time of day through the shift.

An officer collects Eli when an approved shift starts and escorts him to work. Declining the pickup or choosing **End this shift early** damages work skill and the supervising officer’s opinion, and limits applications to one per day through the next in-game day. Repeat violations within a week can bring a fine and extend the one-form restriction. Work already accepted during a shift still counts toward pay. Eli can also call off a shift when exhausted or in urgent need of the toilet. The worksite door offers an emergency call. Staff can assess Eli there and stop the shift. If Eli's health reaches zero there, the worksite and any medical response are recorded in his death report.

| Assignment | Task | Shift | Maximum pay and bonus |
|---|---|---|---|
| Bind Library Books | Collate three folios in sequence for each binding | 90 min | 9 credits and a sketchbook |
| Sort the Laundry | Assign each fabric to the correct wash cart | 75 min | 6 credits and one application of balm |
| Tend the Greenhouse | Measure the requested water before pouring | 105 min | 12 credits and one apple |
| Print Stationery | Move the plate to centre and pull a proof | 80 min | 6 credits and one serving of oats |
| Portion Kitchen Trays | Match meals to the proper dish | 70 min | 9 credits and oats |
| Repair Issue Clothing | Match garment damage to the right repair | 85 min | 9 credits and balm |
| Sort Internal Mail | Route items to outgoing post, the clinic or the library | 65 min | 6 credits and a sketchbook |
| Audit the Stockroom | Compare actual stock with the ledger | 95 min | 12 credits and an apple |
| Check Workshop Lamps | Decide which fixtures are ready, damaged or mislabeled | 90 min | 9 credits and tea |
| Sort Grounds Materials | Separate plant waste, glass and paper | 80 min | 12 credits and an apple |

### Specialist work and risk

Six specialist workrooms have their own tasks and wages. Restore records for up to 18 credits, check laboratory samples for 24, run the ledger for 30, test audio equipment for 39, refurbish seats for 45, or certify orders for 54. The shop lists their prerequisites. Some jobs need a particular item, a paid permit or both. The archive needs an Indexing manual. The audio bench needs a Test badge found in workshop stock and a permit. Certification accepts a paid permit or a Master docket from the workshops. The original pay rules still apply to incomplete batches and corrections.

Look under **Nearby items** in the dining hall or common area, or check the labelled items in the shift and shop panels. The displayed objects are present in the scene and vary with its stock. Some items can only be found there. On-duty wardens raise the risk of getting caught early and make the puzzles harder. Other residents add a smaller risk and may compete for the same object. Their progress appears if a race begins. The first to finish takes the item.

The theft panel shows the rule for each challenge. Use the on-screen buttons or **1–4**. Challenges include recall, shifting sequences, switching pairs and matching a symbol on the timing cue. Failure can end a shift or visit. Discipline can include fines, shopping restrictions, loss of meal access, injury or time in the holding booth.

### Survival and the doctor's report

Health drops faster when severe shortages overlap. Long periods of extreme distress and very low mood can lead to a fatal, offscreen crisis. Eli gives explicit warnings when he feels unsafe. Medical staff can ease an immediate crisis, and rest and company help him recover. When he dies, the doctor's first-person report uses the actual timeline, contributing needs, care received, and location.

### Operation board and shared locker

The grounds are generated once per sentence. Hover over **Eli → Explore the grounds** between activities, day or night. Explore from the chalk arch, collect the diamond-shaped finds, and choose **Mark chart** to keep all the ground you have seen. Return to the arch with the satchel. A jailbreak uses those same walls, landmarks, caches and pins. A quiet survey leaves the defences alone. An alarm or capture changes the traps and patrols on future outings. Daylight, larger parties and unannounced individual room checks increase the risk. **Full chart** switches between local and overview maps.

In **Locker → Plan board**, choose the operation, edit attendance and assign duties and shares. Mark the next outing as a survey to bring briefed companions exploring. The board lists who still needs the latest draft. Recruit and dismiss people face to face. Whistle from Eli's dot to call available teammates to a group conversation. Read the draft aloud, or relay it to one person through their dot. Someone on shift or out of reach misses the meeting. Residents and officers sometimes offer information about room checks and patrol colours. Paid information can still be wrong. A teammate with an information assignment can spend shared credits or thread and will give you the news when you next speak.

The **Team locker** grants one transfer session each game day. Move several items or credits before closing the ledger. NPC leaders control withdrawals. Eight keepsakes can be found in the grounds, including chalk, a chess rook, a patch, and a book of riddles. Use or store them under **Manage field finds**, or choose **Offer a gift** under **Let's make a deal** in conversation. Spare shirts, trousers and shoes are eligible gifts. The actual garment and its condition pass to the recipient.

For a final operation, collect three brass seals and reach **X**. A jailbreak ends the sentence. A shop haul and treasury raid return goods or credits from the prison's stock. The vault needs a blue office seal or an alarm tile. The latter raises the alarm immediately. A survey returns through the starting arch. Anyone left behind faces detention. After a haul, distribute items and money individually or let the game apply the promised shares. Short-changing someone can cost trust, a crewmate, or a confrontation. An NPC leader handles their own settlement.

The original synthesized music changes with the location, time, work, and arcade activity. Press **F8** anywhere or use **Session → Background music** to toggle the score independently of sound effects. The setting is remembered between sessions.

The orientation TV has its own instrumental score, spoken English narration, and scene sounds. Pausing holds the soundtrack, seeking follows the tape position, and fast-forward and rewind play distinct reel sounds. **Voices and effects** controls narration, button clicks, movement, combat and activity sounds. **Background music** controls the score, including the tutorial theme. The bundled narration runs offline. To regenerate it with eSpeak NG, run `python3 tools/bake_orientation.py` from the source directory.

### People, equipment and training

Choose **Start a conversation** on a person's dot. Follow their replies into information, an exchange, a private meeting, or a group escape proposal. Ask what they can contribute, show your preparation, and invite them. Residents and officers can occasionally approach Eli with a trade when they need something they lack. A public visit can pass without an offer. Courage, sentence, and the relationship with Eli influence recruitment decisions. Officers differ over gifts and payments.

At the exchange counter, choose the item from Eli's locker on the left and the item to request on the right. Propose a swap, offer credits, or give a gift. **Ask about equipment** opens the contact's available stock. Equipment appears with Eli's belongings. Firearms require ammunition, and each shot spends a round.

The **gym** opens during common-area hours. Choose a station from the equipment dot and wait if another resident is using it. Completed sets build strength. A mat, hand weights, and a training pad support different sets in the cell. Hand weights and training pads are sold at the shop counter. In a confrontation, **Brace** reduces incoming damage and strengthens the next attack. More training unlocks Combination, Counter, and Guarded strike. Witnesses and the opponent's injuries affect disciplinary consequences.

On Linux the default data directory is `$XDG_DATA_HOME/window-diary` or `~/.local/share/window-diary`. On Windows it is `%LOCALAPPDATA%\Window Diary`. Use `--data-dir DIRECTORY` to choose a different location, or `--seed NUMBER` to reproduce the initial seed. Saves live in the `saves/` folder under that directory. Use **Save** for six manual slots and **Load** to browse them and the rolling autosave. During ordinary play the game autosaves every three game hours and when you close the game. If an earlier `sentence.wd` is present, select **Earlier save**. Earlier saves continue with their original rules.

### Developer console

Press **~** and enter `/help`. Use `/people`, `/needs`, `/items` and `/upgrades` to look up IDs. `/state` shows the prison's current resources and `/specs on` puts a short debug summary on the HUD. `/specs off` hides it again. Use `/credits 50`, `/item 2 1`, `/upgrade 0 on`, `/kill 3` or `/kill all` to exercise game states. The full list includes health, trust, restocking, staffing, permits, lockdown and time controls. Changes made through the console carry into saves.

## Build and test

Install Git LFS, then clone and download the voice bank.

```sh
git lfs install
git clone git@github.com:Shorehamax/Prison_Life_Simulator.git
cd Prison_Life_Simulator
git lfs pull
```

From the source directory, install a C++20 compiler, CMake 3.25+, Ninja, the Vulkan SDK or system development package with `glslc`, and GLFW **3.4.0** with its CMake package. The tested Linux toolchain was GCC 15.2, CMake 4.2.3, and glslc from Shaderc 2026.1. Run these commands on Linux.

```sh
cmake --preset linux
cmake --build --preset linux
ctest --preset linux
./build/linux/window_diary
```

The headless preset builds only the standard-library simulation and tests.

```sh
cmake --preset headless
cmake --build --preset headless
ctest --preset headless
./build/headless/diary_headless --replay assets/dialogue.txt /path/to/sentence.wd
```

Use a Visual Studio developer shell with Ninja and the Vulkan SDK for Windows. Point `CMAKE_PREFIX_PATH` at your GLFW 3.4.0 install if CMake does not find it. If GLFW was installed as a shared library, make its DLL available alongside the executable. Put the SDL 3.4.2 `SDL3.dll` beside the executable to enable sound. Windows build and runtime are untested.

```powershell
cmake --preset windows
cmake --build --preset windows
ctest --preset windows
.\build\windows\window_diary.exe
```

Run the native Linux smoke test with the Khronos validation layer.

```sh
mkdir -p build/verification
./build/linux/window_diary --x11 --validation --seed 12 \
  --smoke build/verification/frame.ppm --data-dir build/verification/desktop
```

Use `--smoke-registration` in place of `--smoke` to check just the tutorial, morning visit, application form, and skill evaluation.

The smoke path uses its own save directory. For verification on a machine with no display socket and a driver supporting `VK_EXT_headless_surface`, use the same executable.

```sh
VK_DRIVER_FILES=/usr/share/vulkan/icd.d/lvp_icd.json \
  ./build/linux/window_diary --headless-surface --validation --seed 12 \
  --smoke build/verification/headless.ppm --data-dir build/verification/headless
```

Stage the Linux package with the same host libraries using the packaging script.

```sh
tools/package_linux.sh build/linux build/package /usr/lib/x86_64-linux-gnu
tar -C build -czf window-diary-linux-x86_64.tar.gz package
```

## Simulation and report rules

The simulation advances at 30 fixed steps per second. A modern game minute takes 20 steps. The seed, property selection, sentence length and ordered inputs reconstruct care, purchases, shift moves, room switches and escape decisions. Version 15 saves preserve registration rounds and applications already filed. Version 14 saves preserve the activity queue and changes to it. Version 13 saves include demand-based application limits. Version 12 saves include pending forms and their decisions, garment wear, laundry, waste and clinic notes. Version 11 saves reconstruct active meetings, actor rosters, inventories, trust, market exchanges, rival puzzles and developer commands and include an integrity check. Version 10 saves replay daily timetables, competing residents, meals, shared venues and work bookings. Version 9 saves replay the original shop, specialist work, theft and updated survival rules. Version 8 saves use the revised treatment, activity and work-pay rules. Version 7 saves include the timed schedule and purchases of cell fittings. Version 6 saves include intake access, progression and supplies. Version 5 saves include object-based care. Version 4 saves preserve the shift booking, travel, medical calls and dialogue rotation through replay. Older saves replay under their original rules up to the saved time. Desktop loads of version 12 and newer can then use the current work registration and prison services. Loading a long sentence replays time served.

Within a step, activity and visit transitions apply first. Needs and illness then affect health on the game minute. Treatment can finish before the complete visit. In standard sentences, death takes precedence over release. In a death sentence the deadline takes precedence over an escape resolving on that same step. A resolved escape can end or extend the sentence. An unresolved bid cannot hold a resident beyond expiry. The final gameplay state freezes while the ending animation runs.

### Writing

Each of Eli's 36 needs has **12 individually written lines**, grouped by urgency. The game spaces reminders and favors lines he has heard least recently. The other dialogue table contains **668 authored entries**, including four lines for each of 71 cell routines. The atmosphere table has 150 written observations selected by scene and room state. The earlier save rules keep their generated dialogue pools.

The live medical report uses 240 written observations and combines them with the actual readings and treatment. Doctor death report variants describe recorded causes and intervals of severe need. Earlier casebook text is retained for older replay rules. Workshop captions respond to the job and time of day.

### Art, audio and verification

The Vulkan renderer uses HDR lighting, metal/roughness materials, weather-dependent daylight and window skylight, a local reading lamp, filtered cast shadows, screen-space contact shading, post-process antialiasing and tone mapping. The cell has glazed tiles, a detailed window frame, painted fittings and visible upgrades. The character uses the CC0 MakeHuman hm08 head and garment helper, a weighted articulated uniform, two-bone arm IK, animated eyes and articulated fingers. Seventeen worksites, a shared shower block, a shop, a dining hall, a recreation court, a holding booth, a corridor and the escape courtyard accompany the cell. Windows show light and conditions ranging from clear skies to snow, fog and storms. Clickable markers identify lockers, people and nearby objects. The new shared spaces have animated residents, staged dining and ball play, and objects where theft is available. Local light spill, surface detail and work poses were refined. The update adds a movable stool, a dining tray and spoon, running water and basin hardware, a flushing toilet, and a cabinet, hamper and cloth props. Eli uses shared object coordinates for hand contact. Surface scans and the outdoor view are CC0 Poly Haven assets. The exact sources, authors and licenses are included in `licenses/`.

The project includes baked assets for offline use. Edit or replace room meshes in `src/scene.cpp`, keeping physical surfaces aligned with `src/physics.cpp`. The portrait and uniform can be rebuilt from the credited OBJ using `tools/bake_head.py INPUT.obj assets/portrait.mesh` and `tools/bake_uniform.py INPUT.obj assets/uniform.mesh` with Python. The material atlas can be rebuilt using `python3 tools/bake_materials.py IMAGE_DIRECTORY assets/materials.ppm` with Pillow and the credited source images.

Edit `dialogue.txt`, `voices-life.txt`, `observations.txt`, `care-notes.txt`, `ambience.txt`, `ambience-more.txt`, `voices-more.txt`, `casebook.txt`, `medical-notes.txt`, `workshop-notes.txt`, `specialist-notes.txt`, `enterprise.txt`, `needs.txt`, `context.txt` `community.txt`, `services.txt` and `assessment.txt` under `assets/` to change the writing. Keep stable IDs and the existing ordering of needs and contexts for replay compatibility. To rebake synthetic voices run `python3 tools/bake_voice.py assets` with eSpeak NG 1.52 installed. The bank is mono signed 16-bit little-endian PCM at 22,050 Hz. The game reads clips on demand from disk. To rebake the font atlas, pass the asset directory and the four documented font files to `tools/bake_type.py`. The shipped fonts are Lato and DejaVu Serif.

The simulation suite exercises rotating timetables, shared serving quotas, public theft, social play, fixed bookings, closures, save replay, specialist wages, overlapping health risks, crisis response and the doctor report. It also covers collidable routes and motion tracks for 71 cell routines, supplied activity costs, the five access tiers, modern 1-, 3-, 7- and 14-day care, old-format saves, all ten minigames, travel and mid-shift saves, workplace emergencies and death, dialogue rotation, daily shift reset, and mid-escape saves, accounting, separate elimination outcomes, medical ordering, and 1,536 seeded escape attempts. The graphics smoke path drives intake, the console, two save slots, conversations, private meetings, theft races, the paused evening notice, dining hall, queue, shop, common area, ball play and booked work travel. The same run also exercises the earlier scenes, reports, theft, care, multiple endings, report export, resize and restart. It writes a main frame, a close-up, intake and scene frames alongside the specified capture path.

Linux x86-64 has been exercised on an NVIDIA GeForce RTX 5070 with an X11 desktop and SDL audio, and on the Mesa llvmpipe software renderer. The packaged native smoke runs completed with zero Vulkan validation warnings or errors. Windows and other graphics drivers have not been tested. Voices are synthesized and several everyday activities share gestures.
