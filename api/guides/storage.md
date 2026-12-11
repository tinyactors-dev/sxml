# Prepare data for repeated queries

If your app keeps asking the same questions about a large file, you can prepare the parts it needs once and reuse them. SXML calls each finished, fixed version of that prepared data a storage snapshot.

## When prepared storage pays off

Imagine a map of Estonia. OpenStreetMap is a public map database built by volunteers. It contains information about roads, towns, and other features. When someone clicks a town in your app, you might need just its name and coordinates. Reading and parsing the whole map file for every click would repeat a lot of work.

You can still start with the original file. If you only need one report, [process it in one pass](/guide/streaming). If you're exploring and expect your questions to change, [keep the document as a tree](/guide/execution) so each query can follow a different part of it. Prepared storage starts to make sense when you know what the app will ask for and expect it to ask often.

[Explore the Estonia map](/playground/) to see the kind of questions you can ask of this data.

## Keep the fields your app needs

Suppose every click sends the town's identifier. When you import the map, copy its town identifiers, names, and coordinates into a smaller collection of records. This selection of fields is called a **projection**. Save a lookup that tells you where to find each town. That lookup is an **index**.

| | What happens when someone clicks a town? |
| --- | --- |
| Read the original file each time | Read map data until you find the town, then extract its name and coordinates. |
| Prepare the records once | Look up where the town is stored, read that part of the prepared data, and return its name and coordinates. |

The import takes time and creates extra data to store. The benefit comes from doing less work on each click. Keep the original file so you can answer new questions or rebuild the prepared records when the map changes.

## Give readers a stable version

Map updates can arrive while someone is using the app. Build the new records and index in a private location. Once both are ready, mark that version as current. A lookup already in progress can finish using the old version, and the next lookup can use the new one. Each complete version is a **snapshot**. A reader uses the index and records from the same snapshot, so the index always points into the data it was built for.

The application chooses what to store, how to find a record, and where the bytes live. SXML's storage interface lets the program read part of a chosen snapshot and ask the application to make a completed version current. The bytes can be in memory or in a file.

## Read from a known generation

In the C interface, a snapshot's version is called its **generation**. Describe the data and how to read it with [`sxml_storage_source`](/reference/c/storage#sxml_storage_source). Use [`sxml_storage_reader_begin`](/reference/c/storage#sxml_storage_reader_begin) to request bytes at a particular offset, then [`sxml_storage_reader_poll`](/reference/c/storage#sxml_storage_reader_poll) to check whether they're ready. If a read is pending, wait for the application to signal progress before polling again. The returned bytes stay available until you call [`sxml_storage_reader_clear`](/reference/c/storage#sxml_storage_reader_clear) or [`sxml_storage_reader_destroy`](/reference/c/storage#sxml_storage_reader_destroy). Copy them before that if you need to keep them.

For a file that stores a column of signed 64-bit little-endian integers, [`sxml_storage_integer_import_create`](/reference/c/storage#sxml_storage_integer_import_create) and [`sxml_storage_integer_import_poll`](/reference/c/storage#sxml_storage_integer_import_poll) can turn that column into a sequence of integers for a query. You set how many bytes the importer reads at once. The finished sequence still needs room in memory.

The [C storage examples](https://github.com/tinyactors-dev/sxml/blob/40b1982cfb68bdfc03d502bf0b4a114ec7dc08d4/docs/STORAGE_INTERFACE.md#read-from-an-immutable-snapshot) show how to read a snapshot and publish a new one. The [complete indexed-pages example](https://github.com/tinyactors-dev/sxml/tree/40b1982cfb68bdfc03d502bf0b4a114ec7dc08d4/examples/indexed-pages) starts with a small parts inventory and also includes an OpenStreetMap example.

## Publish from staging

Use [`sxml_storage_writer_create`](/reference/c/storage#sxml_storage_writer_create) to give the writer a private place to build the new version. Write bytes through [`sxml_storage_writer_output`](/reference/c/storage#sxml_storage_writer_output). With [`sxml_storage_writer_publish`](/reference/c/storage#sxml_storage_writer_publish), name the current version you expect and the new version to publish. The application can reject the change if another writer has published in the meantime. Close the writer with [`sxml_storage_writer_destroy`](/reference/c/storage#sxml_storage_writer_destroy). If you can't tell whether publication succeeded, check which version is current before retrying or deleting any files.

See the [C storage reference](/reference/c/storage) for the read and publish contracts.

## Host implementation contract

Pin the source generation and immutable extent on retain. Validate length, offset and budget, including overflow, before forwarding any request to the backing store. Define return and cancellation paths for both owned scratch buffers and loan tokens. Readers must continue seeing their old generation across a publication. Stage privately, then synchronize and compare the expected generation when changing the authoritative manifest. Decide durability in the host and test conflict, cancellation, short reads and ambiguous commit outcomes. Use versioned, endian-explicit byte layouts and validate offsets on every independent open before constructing query values from the selected records.
