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
