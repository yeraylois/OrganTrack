# Contributing

Changes reach `main` through pull requests, squash merged. The PR title becomes the commit message, so it must follow [Conventional Commits](https://www.conventionalcommits.org/en/v1.0.0/):

```
type(optional scope): description
```

Types: `feat`, `fix`, `docs`, `refactor`, `perf`, `test`, `build`, `ci`, `style`, `chore`, `revert`. Write the description in lowercase, imperative mood, with no trailing period. Add `!` after the type for breaking changes.

```
feat: run the cooler node on the Raspberry Pi 5
fix: keep the node alive on malformed MQTT orders
```

## Sign-off

Signing off is mandatory: the commit that lands on `main` carries one `Signed-off-by` line for each author and co-author. Sign your commits with `git commit -s`, and add anyone who worked with you as a co-author:

```
git commit -s -m "feat: run the cooler node on the Raspberry Pi 5" -m "Co-authored-by: Name Surname <email>"
```

Leave `Signed-off-by` out of the PR description. On a squash merge GitHub copies the sign-offs from the commits, and the Sign-off workflow adds to the description one line for every author or co-author who has not signed any commit, with the name and email that appear in the commit. Nobody ends up signed twice.
