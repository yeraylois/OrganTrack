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

Signing off is mandatory. Every commit carries a `Signed-off-by` trailer with the identity of whoever wrote it, which `git commit -s` adds:

```
git commit -s -m "fix: keep the node alive on malformed MQTT orders"
```

The squash merge takes the PR description as the commit body on `main`, so the description must end with that same line as well:

```
Signed-off-by: Name Surname <email>
```

A workflow fails the pull request when the description or any of its commits lacks the trailer.
