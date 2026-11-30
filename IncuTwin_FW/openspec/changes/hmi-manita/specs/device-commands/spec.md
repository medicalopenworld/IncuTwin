## MODIFIED Requirements

### Requirement: test_melody [manual]
`cmd/test_melody` SHALL reproducir la melodía "Bebé detectado" al volumen configurado (si el
volumen es Apagado no suena nada). Payload opcional `{"melody":"boot"|"baby"|"parents"|"test"|"hand"}`
para elegir otra (`hand`: la de «Coge mi manita»).

#### Scenario: Prueba de altavoz
- **WHEN** llega `cmd/test_melody` con volumen Alto
- **THEN** suenan las tres notas de "Bebé detectado"

#### Scenario: Fanfarria a petición
- **WHEN** llega `{"melody":"parents"}`
- **THEN** suena la fanfarria completa

#### Scenario: Melodía de «Coge mi manita»
- **WHEN** llega `{"melody":"hand"}` de día
- **THEN** suena la melodía de fin de «Coge mi manita» (~1,6 s)
