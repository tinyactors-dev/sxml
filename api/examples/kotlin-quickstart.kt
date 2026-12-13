import dev.tinyactors.sxml.Processor

fun main() {
    Processor().use { processor ->
        val jobs = processor.parse("<jobs><job status='queued'/><job status='done'/></jobs>")
        val expression = processor.compile("count(/jobs/job[@status = \$state])", variables = listOf("state"))
        expression.evaluate(context = jobs, variables = mapOf("state" to "queued")).use { count ->
            println("Queued jobs: ${count.serialize(mapOf("method" to "text"))}")
        }
    }
}
