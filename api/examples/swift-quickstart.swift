import Sxml

let processor = try Processor()
let jobs = try processor.parse("<jobs><job status='queued'/><job status='done'/></jobs>")
let expression = try processor.compile("count(/jobs/job[@status = $state])", variables: ["state"])
let count = try expression.evaluate(context: jobs, variables: ["state": "queued"])
print("Queued jobs: \(try count.serialize(["method": "text"]))")
