# Cómo contribuir

Todo cambio llega a `main` por pull request, y GitHub lo integra con squash: junta los commits de la rama en uno solo y le pone como mensaje el título de la PR. Así que el historial de `main` es, literalmente, la lista de títulos de las PR.

Ese título tiene que seguir [Conventional Commits](https://www.conventionalcommits.org/es/v1.0.0/). El check «Conventional Commits title» lo revisa cada vez que abres o editas una PR, y GitHub no te deja integrarla hasta que sale en verde.

## Formato del título

```
tipo(ámbito opcional): descripción
```

La descripción va en inglés, como el resto del historial: en minúscula, en imperativo y sin punto final.

| Tipo | Cuándo usarlo |
|---|---|
| `feat` | Funcionalidad nueva en el nodo, los flujos o el dashboard |
| `fix` | Corrección de un fallo |
| `docs` | Solo documentación, diagramas o imágenes |
| `refactor` | Cambio de código que no altera el comportamiento |
| `perf` | Mejora de rendimiento |
| `test` | Pruebas |
| `build` | Dependencias o entorno (`.devcontainer`, paquetes) |
| `ci` | Workflows de GitHub Actions |
| `style` | Formato, sin cambios de lógica |
| `chore` | Mantenimiento que no encaja en los anteriores |
| `revert` | Deshace un commit anterior |

Si el cambio rompe algo que ya funcionaba, por ejemplo el formato del JSON que publica el nodo, pon `!` detrás del tipo: `feat!: ...`.

Tres títulos que ya están en el historial:

```
feat: run the cooler node on the Raspberry Pi 5
fix: keep the node alive on malformed MQTT orders
docs: add the Fritzing diagrams of the cooler node
```

## Commits de la rama

En tu rama puedes escribir los commits como quieras, porque a `main` solo llega el título de la PR. Si también siguen el formato, quien revise la PR entiende cada paso sin abrir el diff.
