# Relay for crash reports

Players can agree to send a report when the game crashes. The launcher sends it to this small [Cloudflare Worker](https://developers.cloudflare.com/workers/), which passes it on to a private Fluxer channel. The channel's webhook address stays a secret of the Worker, so nobody can read it from the launcher and post into the channel.

The Worker stores and logs nothing. It uses the sender's network address only to limit how often one sender may report (6 an hour), and does not pass it on.

## Set it up

1. In Fluxer, make a channel that only the developers can see. Create a webhook for it under the channel's settings and copy its address.
2. Create a free Cloudflare account. The Worker's address shows the name you choose for the account's subdomain, and it is public in the launcher.
3. Open **Workers & Pages**, create a Worker, open its code editor, replace everything with [`worker.js`](worker.js) and deploy.
4. In the Worker, open **Settings → Variables and Secrets → Add**. Type **Secret**, name `FLUXER_WEBHOOK`, value the webhook address. Deploy.
5. Build the launcher with the Worker's address in the environment variable `VODKA_REPORT_URL`, for example `https://reports.example.workers.dev`. Without it, the launcher neither asks for nor offers reports.

To stop all reports at once, delete the Worker. Players then see that a report could not be sent.

## What is sent

`POST` with JSON: `kind` (`crash` or `manual`), `version`, `note` (what the player wrote) and `report`, the same text as **Copy diagnostics**. The answer is `{"id": "K7QX2M4R"}`, the number the player sees and the name of the file in the channel.

The tests are in `launcher/tests/reports.test.mjs`.
