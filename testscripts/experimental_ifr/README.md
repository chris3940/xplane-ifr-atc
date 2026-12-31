# IFR scenarios

Seven IFR scenarios, part of `make test` since 2026-12-31 (90 assertions, all
pass). They were set aside for months because the harness, not the plugin, was
missing things. A scenario declares them in `context`:

- `flight_plan: true` -- a plan to `ifr_destination` is imported. Without it ATC
  refuses the IFR clearance.
- `atis_letter: "Golf"` -- the field broadcasts information Golf.
- `freqs` -- also says whether the field has a Ground or an Approach. Without
  either it is treated as an information-only field.

In a step, `{squawk}` reads back the code ATC gave, and
`"transponder_code": "assigned"` dials it.

IFR is EU only: these scenarios have no meaning with the US profile.
