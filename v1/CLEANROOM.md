# Hermes Pebble: cleanroom functional spec

What the app does, not how it looks. Based on v0.1.25.

## What it is

- A Pebble Time 2 watch app with an Android companion app.
- It lets you talk to an existing **Hermes** AI server from your wrist.
- The official Pebble phone app carries the Bluetooth link. The companion talks to Hermes over HTTPS.
- Hermes does all the thinking and tool use. The app only sends questions and shows answers.

## Asking Hermes

1. The user dictates a question with the standard Pebble dictation.
2. The transcript is shown for review before anything is sent.
3. From review the user can:
   - **Send**: text answer only.
   - **Send + voice reply**: text answer, which is also spoken on the watch when it's ready.
   - **Dictate again**.
   - **Cancel**.
4. Quick Launch can open the app straight into dictation.

**Delivery is safe:**

- The watch keeps the transcript saved until the phone confirms it has stored it.
- This survives app restarts and lost connections. The user can resume or discard a stuck draft.
- Each request has a unique ID, so retries never create a duplicate Hermes request.

## Progress and answers

- The watch shows live progress: waiting for phone, queued, submitting, accepted, working, needs approval, answered, failed, stopped, cancelled, or outcome unknown.
- A running request can be **stopped**. Stopping doesn't undo work Hermes has already done.
- When the answer arrives, the watch shows it automatically under the original question.
- The watch **vibrates once** when an answer completes, but not during Quiet Time.
- Long answers load from the phone in small pieces, only as the user reads. Unread text never crosses Bluetooth.
- **Recent** shows the last 3 items. Any answer can be reopened, refreshed, or fetched again later.
- If Hermes needs approval, the request waits until the user acts in Hermes. The app never approves anything itself.

## Replying and conversations

- **Reply to Hermes**: dictate a follow-up in the same conversation.
- **New conversation**: start a fresh context.
- **Auto new conversation**: after a set idle time with no request or answer (default 4 hours), a new conversation starts on its own. Open watches are kept in sync.

## Voice replies

- A voice reply can be requested in three ways:
  - **Send + voice reply** at send time.
  - **Play voice reply** on any saved answer, including old ones. It can be replayed.
  - A play shortcut while reading an answer.
- Opening or refreshing an answer never starts speech on its own.
- The phone makes the speech with its **offline** text-to-speech voice, in the phone's language. No extra API key is needed.
- Speech runs at 1.5× speed. It covers the first 400 characters. Longer answers end with "Read the rest on your watch."
- Audio is compressed (IMA ADPCM, 8 kHz) and streamed into a small RAM buffer on the watch.
- Playback starts after about 1.7 s of audio has arrived and keeps going while the rest streams in.
- The watch reports voice progress (requesting, sending, playing, errors).

**Voice stops or is refused when:**

- the user goes back,
- dictation starts,
- the watch app closes,
- Quiet Time is on (even if the speaker is not muted), or
- the watch speaker is muted or busy.

Voice is never saved or resumed later.

**Brief replies (optional):** Hermes is asked to answer in short, plain sentences, with no Markdown, lists, tables, or emoji. These are easier to read on the watch and sound better spoken.

## Voice memos (watch flash)

- The user records a memo with the watch microphone. Audio is saved **straight to the watch's flash storage**.
- Up to 2 minutes per memo. Several memos can wait at once, within the watch's storage limit.
- Audio is 8 kHz speech quality, compressed to 4-bit ADPCM (4 KB per second).
- Before sending, the user can play the memo on the watch speaker (not during Quiet Time or mute) or delete it.
- **Send** puts the memo in the watch's outbox.

**Store and forward:**

- Queued memos stay in watch flash until the phone confirms it has them. They survive the app closing, watch restarts, and lost connections.
- The watch sends them **in the background** whenever the phone is reachable, even with the app closed and even hours later.
- Memos are sent oldest first. Each one is checked for length and checksum, and resent if anything is missing. A resend never makes a duplicate.
- The watch frees the flash copy only after the phone confirms it.

**Status on the watch:** waiting for phone, sending %, on phone.

**Open, must be solved: what happens after the memo reaches the phone.** The memo is meant to reach Hermes, but this spec doesn't say how yet. Hermes' HTTP API doesn't accept audio, so a solution is required.

Requires watch firmware 4.43 or newer and microphone permission in the Pebble app.

## Handwritten notes

- The user can draw characters one by one on the touch screen, with spaces and undo.
- One note is saved on the watch at a time, up to 2 KB of strokes.
- It works offline and syncs to the phone when connected. The watch copy is freed only after the phone confirms it has stored the note.
- There's no handwriting recognition, and nothing is sent to Hermes.

## Watch settings

- **Touch navigation**: on or off.
- **Reconnect phone**: re-link to the companion.
- **Saved draft**: resume or discard an unsent transcript.

## Phone settings

**Connection**

- **Hermes server URL**: HTTPS API root, which may include a path.
- **Hermes API key**: sent as a Bearer token and stored encrypted.
- **Extra access header**: optional, for a proxy like NetBird. It has an on/off switch, a custom header name, and a secret value stored encrypted.
- **Test connection**: a read-only check of the Hermes API.

**Watch link**

- **Pebble host app**: picked automatically if there's only one.

**Behavior**

- **Brief watch replies**: off by default.
- **New conversation after inactivity**: off, 1, 2, 4 (default), 8, or 24 hours.
- **New conversation**: start a fresh context from the phone.
- **Result notifications**: optional, off by default, with private lock-screen content.
- **Note sync notifications**: optional alert when a handwritten note arrives.

**Tools**

- **Clear history**: removes finished items only.
- **Open watch app & test link**: checks the watch connection both ways.
- **Play test sound on watch**: plays a short bundled clip on the watch speaker.
