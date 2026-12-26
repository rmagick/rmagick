# frozen_string_literal: true

require_relative 'support/simplecov' if ENV['COVERAGE'] == 'true'
require_relative 'support/matchers'
require_relative 'support/gc_compaction'
require_relative 'support/helpers'
require_relative 'support/imagemagick_version'
require_relative 'support/ractor_helpers'
require_relative 'support/resource_limits'
require_relative 'support/to_str_duck'

require 'pry'
require 'rmagick'
require 'rvg/rvg'
require 'tmpdir'

root_dir = File.expand_path('..', __dir__)
IMAGES_DIR = File.join(root_dir, 'doc/ex/images')
FIXTURE_PATH = File.join(__dir__, 'fixtures')
FILES = Dir[IMAGES_DIR + '/Button_*.gif']
FLOWER_HAT = IMAGES_DIR + '/Flower_Hat.jpg'
IMAGE_WITH_PROFILE = IMAGES_DIR + '/image_with_profile.jpg'

RSpec.configure do |config|
  config.include(TestHelpers)
  config.include(GCCompaction)
  config.include(ImageMagickVersion)
  config.extend(ImageMagickVersion)
  config.include(RactorHelpers)
  config.include(ResourceLimits)

  config.around(:example, :in_tmpdir) do |example|
    Dir.mktmpdir { |dir| Dir.chdir(dir) { example.run } }
  end
end

if GC.respond_to?(:verify_compaction_references)
  at_exit do
    # Verify to move objects around, helping to find GC compaction bugs.
    # Run last, because it may consider more effective if the object
    # has been generated to some extent.
    GC.verify_compaction_references(expand_heap: true, toward: :empty)
  end
end
