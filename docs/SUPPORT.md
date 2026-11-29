# Human support (live chat with an agent)

The SkyLink assistant answers most questions. When it cannot, or the applicant asks for a person, the same chat window switches to a **live conversation with a support agent**.

## For the applicant
1. Ask for a person ("I want to talk to a human", "عايز اكلم موظف") or press the headset button in the chat window. After an answer the assistant could not give, a **Talk to a human** button appears under it. Signed-out visitors are asked to sign in first.
2. The recent chat with the assistant is copied into the conversation, so the agent has the context and the applicant does not repeat themselves. The applicant can also link one of their own bookings.
3. While waiting, the window shows the place in line and whether any agent is online. If nobody is online the applicant can still write: a notification (bell) arrives when an agent replies.
4. When an agent takes the chat, a line says who joined. The window checks for new messages every 3 seconds (every 4 seconds while waiting, every 12 seconds in a background tab).
5. The applicant ends the chat with a 1-5 star rating and an optional comment. A conversation that is still open when the page is reloaded (or the next day) opens again by itself. There is one open conversation per applicant.

## For agents and administrators
* Agents land on **/agent** after signing in; the link is also in the navbar. Demo agent: `agent1@visa-demo.example` / `Agent@12345`.
* **Waiting** (oldest first, with minutes waited), **My chats**, **Closed**. The list refreshes every 5 seconds.
* A waiting chat can be read by any agent, but only the agent who presses **Take this chat** can answer; if two agents press it at the same moment exactly one wins (the other sees "Another agent already took this conversation").
* **Online / Offline** switch: applicants see how many agents are online. An agent counts as online only while switched on **and** seen in the last 2 minutes (the inbox page keeps the "last seen" time fresh), so a closed browser does not look available.
* **Internal notes** per conversation: visible to the support team only, never to the applicant.
* Admins can read every conversation and close it, but only the assigned agent writes in it.
* Agents do not see the assistant window.

## Notifications and e-mails
`support.joined` (an agent took the chat) and `support.reply` (a reply arrived; only the first message of a burst notifies, so the bell is not flooded). Each also writes a simulated e-mail. Clicking one of these notifications opens the chat window.

## Rules enforced by the server (src/services/support_rules.hpp)
| Action | Who |
|---|---|
| Read | the applicant who owns it; an agent: waiting chats and their own; an admin: all |
| Write | the owning applicant (while open); the assigned agent (after taking it) |
| Take | agents and admins, only while waiting |
| Close | the owning applicant; the assigned agent; admins |

Messages are limited to 1000 characters and 30 per minute per person. Messages the browser sends are text only, shown as text (never as HTML).

## API
See API.md, section "Human support".
