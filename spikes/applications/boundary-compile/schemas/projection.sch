<schema xmlns="http://purl.oclc.org/dsdl/schematron" queryBinding="xpath31">
  <title>Cursor event projection against its public interface</title>
  <param name="interface-uri"/>
  <let name="api" value="doc($interface-uri)/package/interface[@name='api']"/>
  <let name="events" value="$api/variant[@name='event']/arm"/>
  <pattern>
    <rule context="projection">
      <assert id="event-coverage" test="deep-equal(sort(event/@name ! translate(., '_', '-')), sort($events/@name ! string(.)))">Supply one mapping for every public event.</assert>
    </rule>
    <rule context="event">
      <let name="event-name" value="translate(@name, '_', '-')"/>
      <let name="record" value="$api/record[@name = $events[@name = $event-name]/type/@name]"/>
      <assert id="event-fields" test="deep-equal(sort(*/@name ! translate(., '_', '-')), sort($record/field/@name ! string(.)))">Map each public event field exactly once.</assert>
    </rule>
    <rule context="variant">
      <let name="event-name" value="translate(../@name, '_', '-')"/>
      <let name="field-name" value="translate(@name, '_', '-')"/>
      <let name="type-name" value="string(@type)"/>
      <let name="target" value="$api/variant[@name = $type-name]"/>
      <assert id="variant-type" test="exists($target) and $api/record[@name = $events[@name = $event-name]/type/@name]/field[@name = $field-name]/type/@name = $type-name">Use the variant type declared on this event field.</assert>
      <assert id="variant-coverage" test="deep-equal(sort(case/@name ! translate(., '_', '-')), sort($target/arm/@name ! string(.)))">Supply one mapping for every value case.</assert>
    </rule>
    <rule context="case">
      <let name="type-name" value="string(../@type)"/>
      <let name="arm-name" value="translate(@name, '_', '-')"/>
      <let name="record" value="$api/record[@name = $api/variant[@name = $type-name]/arm[@name = $arm-name]/type/@name]"/>
      <assert id="case-fields" test="deep-equal(sort(field/@name ! translate(., '_', '-')), sort($record/field/@name ! string(.)))">Map each public payload field exactly once.</assert>
    </rule>
  </pattern>
</schema>
