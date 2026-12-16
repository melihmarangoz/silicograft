# Deploying the site to GitHub Pages

## How the site is built

`site/` is served as it is. Nothing is built on GitHub: `.github/workflows/pages.yml` copies the folder, leaves out
`src/`, `tools/`, `assets/stages/`, `tokens.css` and this file, and runs `site/tools/build_site.py`, which checks that both data sets
and the six viewer pages are there.

- `site/src/` holds the sources. After a change there or in `site/data/`, run `bash design/build.sh` and commit the result.
  `design/README.md` says what the build needs.
- `site/data/{tibia,sockets}` are packages in the sg-site format, version 3 (`docs/SITE_DATA_FORMAT.md`).
- `assets/stages/` and `tokens.css` are kept only because the film refers to them.

## One-time setup (GitHub UI, owner only)

1. Repo -> Settings -> Pages.
2. Under Build and deployment, set Source to **GitHub Actions**.
3. Push to `main` (or run the workflow from the Actions tab). The first
   deploy may ask you to approve the `github-pages` environment.
4. The site appears at `https://melihmarangoz.github.io/silicograft/`.

Pages on a private repository needs a paid plan (Pro, Team or Enterprise).
On the Free plan the Pages settings are unavailable for private repos.

## Custom domain (later)

1. Settings -> Pages -> Custom domain: enter e.g. `www.example.com`, save.
   With the Actions source, GitHub keeps the domain in settings (no CNAME
   file is needed in the artifact; a `CNAME` file in `site/` is ignored).
2. At your DNS provider:
   - Subdomain (`www`): CNAME record -> `melihmarangoz.github.io`.
   - Apex domain (`example.com`): A records -> `185.199.108.153`,
     `185.199.109.153`, `185.199.110.153`, `185.199.111.153`
     (optional AAAA: `2606:50c0:8000::153`, `2606:50c0:8001::153`,
     `2606:50c0:8002::153`, `2606:50c0:8003::153`).
3. Wait for DNS to propagate, then tick **Enforce HTTPS**.
4. Optionally verify the domain (Settings -> Pages -> Add a domain, TXT
   record) to prevent takeover.
5. Re-check the DNS values against GitHub's docs before use; they can change.

## Privacy warning

A Pages site published from a private repository is still **public** on the
internet (unless you are on Enterprise Cloud with private Pages access
control). Anything copied into `_site` is readable by anyone with the URL,
including the viewer data. Do not put unpublished or sensitive material in
`site/` or the viewer data.
