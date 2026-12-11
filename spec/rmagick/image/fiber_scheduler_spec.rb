# frozen_string_literal: true

require 'open3'
require 'tmpdir'
require_relative '../../support/offloading_scheduler'

# RMagick offloads only on Ruby 4.0, which has the C API a scheduler needs to
# cancel and drain a blocking operation (rb_fiber_scheduler_blocking_operation_extract).
offloading = Gem::Version.new(RUBY_VERSION) >= Gem::Version.new("4.0")

RSpec.describe Magick::Image, if: offloading do
  context "with a Fiber scheduler that offloads blocking operations" do
    let(:scheduler) { OffloadingScheduler.new }
    let(:cancelled) { Class.new(StandardError) }
    let(:in_use) { an_instance_of(RuntimeError).and(having_attributes(message: "object is in use by another fiber")) }

    def red_image
      described_class.new(10, 10) { |options| options.background_color = "red" }
    end

    def blue_image
      described_class.new(10, 10) { |options| options.background_color = "blue" }
    end

    def attempt
      yield
    rescue StandardError => e
      e
    end

    def freeze_past_image_freeze(image)
      Kernel.instance_method(:freeze).bind_call(image)
    end

    it "runs heavy calls through #blocking_operation_wait" do
      image = described_class.new(20, 20)

      result = scheduler.run { image.blur_image }

      expect(scheduler.offloaded.size).to eq(1)
      expect(scheduler.completed).to eq(scheduler.offloaded)
      expect(result).to be_instance_of(described_class)
      expect(result.columns).to eq(20)
    end

    it "keeps cheap calls on the calling thread" do
      image = described_class.new(20, 20)

      pixel = scheduler.run { image.pixel_color(0, 0) }

      expect(pixel).to be_instance_of(Magick::Pixel)
      expect(scheduler.offloaded).to be_empty
    end

    it "reads pixels with get_pixels on the calling thread" do
      image = described_class.new(20, 20)

      pixels = scheduler.run { image.get_pixels(1, 1, 10, 10) }

      expect(pixels.size).to eq(100)
      expect(scheduler.offloaded).to be_empty
    end

    it "reads and writes images on the worker thread" do
      blob = scheduler.run do
        image = described_class.read(FLOWER_HAT).first
        image.to_blob { |info| info.format = "PNG" }
      end

      expect(scheduler.offloaded.size).to eq(2)
      expect(scheduler.completed).to eq(scheduler.offloaded)
      expect(described_class.from_blob(blob).first.format).to eq("PNG")
    end

    it "reads the String given to _load when another fiber replaces it" do
      source = red_image
      source.format = "MIFF"
      dump = source._dump(0)
      scheduler.before_next_operation { dump.replace("z" * 200_000) }

      image = scheduler.run { described_class._load(dump) }
      expect(image.pixel_color(0, 0)).to eq(Magick::Pixel.from_color("red"))
    end

    it "reads the String given to marshal_load when another fiber replaces it" do
      source = red_image
      source.format = "MIFF"
      filename, blob = source.marshal_dump
      image = described_class.new(1, 1)
      scheduler.before_next_operation { blob.replace("z" * 200_000) }

      scheduler.run { image.marshal_load([filename, blob]) }
      expect(image.pixel_color(0, 0)).to eq(Magick::Pixel.from_color("red"))
    end

    it "does not let another fiber freeze or share an image that a call changes" do
      image = red_image
      errors = nil
      scheduler.before_next_operation do
        Fiber.schedule { errors = [attempt { image.freeze }, attempt { make_shareable_unwrapped(image) }] }
      end

      scheduler.run { image.flip! }

      expect(errors).to all(in_use)
      expect(image).not_to be_frozen
    end

    it "lets another fiber freeze an image that a call only reads" do
      image = red_image
      frozen = nil
      scheduler.before_next_operation { Fiber.schedule { frozen = attempt { image.freeze } } }

      scheduler.run { image.flip }

      expect(frozen).to be(image)
      expect(image).to be_frozen
    end

    it "does not let marshal_load replace an image frozen past Image#freeze while it loads" do
      source = red_image
      source.format = "MIFF"
      dumped = source.marshal_dump
      image = described_class.new(1, 1)
      scheduler.before_next_operation { freeze_past_image_freeze(image) }

      error = scheduler.run { attempt { image.marshal_load(dumped) } }

      expect(error).to be_kind_of(FrozenError)
      expect(image.columns).to eq(1)
    end

    [
      [:border!, [2, 2, "red"]],
      [:excerpt!, [0, 0, 5, 5]],
      [:flip!, []],
      [:magnify!, []],
      [:resample!, [36]],
      [:resize!, [5, 5]],
      [:rotate!, [90]],
      [:scale!, [5, 5]],
      [:shave!, [2, 2]],
      [:thumbnail!, [5, 5]],
      [:transpose!, []],
      [:trim!, []]
    ].each do |method, args|
      it "does not let #{method} replace an image frozen past Image#freeze while it runs" do
        image = red_image.border(5, 5, "white")
        image.pixel_color(1, 0, "blue")
        pixels = image.export_pixels
        scheduler.before_next_operation { freeze_past_image_freeze(image) }

        error = scheduler.run { attempt { image.public_send(method, *args) } }

        expect(error).to be_kind_of(FrozenError)
        expect([image.columns, image.rows]).to eq([20, 20])
        expect(image.export_pixels).to eq(pixels)
      end

      it "does not let another fiber freeze an image that #{method} changes" do
        image = red_image.border(5, 5, "white")
        error = nil
        scheduler.before_next_operation { Fiber.schedule { error = attempt { image.freeze } } }

        scheduler.run { image.public_send(method, *args) }

        expect(error).to in_use
        expect(image).not_to be_frozen
      end
    end

    it "does not let another fiber use the frozen images of a list while a call reads their clones" do
      image_list = Magick::ImageList.new
      image_list << red_image.freeze << blue_image.freeze
      error = nil
      scheduler.before_next_operation { Fiber.schedule { error = attempt { image_list.optimize_layers(Magick::RemoveDupsLayer) } } }

      scheduler.run { image_list.optimize_layers(Magick::RemoveDupsLayer) }

      expect(error).to in_use
    end

    it "does not let another fiber use an image that ImageList#to_blob links" do
      image = red_image
      image_list = Magick::ImageList.new
      image_list << blue_image.freeze << image
      error = nil

      blob = scheduler.run do
        during_call(-> { Fiber.schedule { error = attempt { image.flip } } }) do
          attempt { image_list.to_blob { |options| options.format = "MIFF" } }
        end
      end

      expect(error).to in_use
      expect(blob).to be_instance_of(String)
    end

    it "does not let another fiber freeze an image that marshal_dump writes" do
      image = red_image
      image.format = "MIFF"
      error = nil
      scheduler.before_next_operation { Fiber.schedule { error = attempt { image.freeze } } }

      scheduler.run { image.marshal_dump }

      expect(error).to in_use
      expect(image).not_to be_frozen
    end

    it "does not let another fiber freeze or share a KernelInfo that a call changes" do
      kernel = Magick::KernelInfo.new("3x3: 1,1,1,1,1,1,1,1,1")
      errors = nil
      scheduler.before_next_operation do
        Fiber.schedule { errors = [attempt { kernel.freeze }, attempt { make_shareable_unwrapped(kernel) }] }
      end

      scheduler.run { kernel.scale(2, Magick::NoValue) }

      expect(errors).to all(in_use)
      expect(kernel).not_to be_frozen
    end

    it "delivers an exception raised into the waiting fiber after the call has completed" do
      image = described_class.new(200, 200)
      scheduler.cancel_next_operation(cancelled.new)

      expect { scheduler.run { image.gaussian_blur(0, 10) } }.to raise_error(cancelled)

      expect(scheduler.completed).to eq(scheduler.offloaded)
      expect(image.columns).to eq(200)
      expect(image.blur_image).to be_instance_of(described_class)
    end

    it "releases the result of a cancelled call", if: offloading && !Gem.win_platform? do
      GC.start
      empty = pixel_cache_size
      image = described_class.new(1000, 1000)
      before = pixel_cache_size

      3.times do
        scheduler = OffloadingScheduler.new
        scheduler.cancel_next_operation(cancelled.new)
        expect { scheduler.run { image.gaussian_blur(0, 0.5) } }.to raise_error(cancelled)
      end

      expect(before - empty).to be >= image.columns * image.rows
      expect(pixel_cache_size).to be <= before
    end

    it "restores the channel mask of a cancelled call" do
      image = red_image
      scheduler.cancel_next_operation(cancelled.new)

      expect { scheduler.run { image.blur_channel(0, 1, Magick::GreenChannel) } }.to raise_error(cancelled)

      expect(image.negate.pixel_color(0, 0).to_color).to eq(red_image.negate.pixel_color(0, 0).to_color)
    end

    it "releases the copies of a call when the respond_to? of the scheduler raises", if: offloading && !Gem.win_platform? do
      raising = Class.new(OffloadingScheduler) do
        def respond_to?(name, *)
          raise IOError, "no answer" if name == :blocking_operation_wait

          super
        end
      end
      GC.start
      before = pixel_cache_size

      3.times do
        image_list = Magick::ImageList.new
        image_list << described_class.new(200, 200) << described_class.new(200, 200)
        expect { raising.new.run { image_list.optimize_layers(Magick::OptimizeTransLayer) } }
          .to raise_error(IOError, "no answer")
        image_list.each(&:destroy!)
      end
      GC.start

      expect(pixel_cache_size).to be <= before
    end

    it "does not let the scheduler destroy an image that a call uses while it is asked to offload the call" do
      scheduler = Class.new(OffloadingScheduler) do
        attr_accessor :victim, :error

        def respond_to?(name, *)
          if name == :blocking_operation_wait && victim
            begin
              victim.destroy!
            rescue StandardError => e
              self.error = e
            end
            self.victim = nil
          end
          super
        end
      end.new
      image = red_image
      scheduler.victim = image

      result = scheduler.run { image.blur_image }

      expect(scheduler.error).to in_use
      expect(image).not_to be_destroyed
      expect(result).to be_instance_of(described_class)
    end

    it "drops the marks of the other fibers in the child of a fork", if: offloading && !Gem.win_platform? do
      changed = described_class.new(200, 200)
      other = described_class.new(200, 200)
      reader, writer = IO.pipe
      scheduler.before_next_operation do
        Fiber.schedule do
          pid = fork do
            reader.close
            child_scheduler = OffloadingScheduler.new
            seen = nil
            child_scheduler.before_next_operation do
              seen = attempt { changed.background_color = "red" }
            end
            child_scheduler.run { other.gaussian_blur(0, 10) }
            writer.write(seen.is_a?(StandardError) ? seen.message : seen.inspect)
          rescue StandardError => e
            writer.write(e.inspect)
          ensure
            writer.close
            exit!(0)
          end
          writer.close
          Process.wait(pid)
        end
      end

      scheduler.run { changed.resize!(100, 100) }
      output = reader.read
      reader.close

      expect(output).to eq('"red"')
      expect(changed.columns).to eq(100)
    end

    it "keeps the marks of a call that goes on in the child of a fork", if: offloading && !Gem.win_platform? do
      image = described_class.new(200, 200)
      parent = Process.pid
      reader, writer = IO.pipe
      seen = nil
      scheduler.before_next_operation do
        pid = fork
        if pid
          writer.close
          Process.wait(pid)
        else
          reader.close
          seen = attempt { image.destroy! }
        end
      end

      result = scheduler.run do
        blurred = attempt { image.gaussian_blur(0, 10) }
        next blurred if Process.pid == parent

        begin
          writer.write("#{seen.is_a?(StandardError) ? seen.message : seen.inspect} / #{blurred.class}")
          writer.close
        ensure
          exit!(0)
        end
      end

      output = reader.read
      reader.close

      expect(result).to be_instance_of(described_class)
      expect(output).to eq("object is in use by another fiber / Magick::Image")
    end

    # Starts the call in a fiber that yields before the worker starts, and forks
    # from the root fiber. In the child, in_child gets that fiber, and what it
    # returns is returned here.
    def abandon_in_child(call, in_child, with: scheduler)
      reader, writer = IO.pipe
      with.before_next_operation { Fiber.yield }
      Thread.new do
        Fiber.set_scheduler(with)
        fiber = Fiber.new(blocking: false) { attempt(&call) }
        fiber.resume
        pid = fork
        if pid
          writer.close
          Process.wait(pid)
          fiber.resume
          with.drain
        else
          reader.close
          begin
            writer.write(in_child.call(fiber))
            writer.close
          ensure
            exit!(0)
          end
        end
      ensure
        Fiber.set_scheduler(nil)
      end.join
      output = reader.read
      reader.close
      output
    end

    def message(result)
      result.is_a?(StandardError) ? result.message : result.inspect
    end

    it "refuses to go on with a call of another fiber in the child of a fork", if: offloading && !Gem.win_platform? do
      image = described_class.new(200, 200)

      output = abandon_in_child(
        -> { image.gaussian_blur(0, 10) },
        lambda do |fiber|
          changed = attempt { image.background_color = "red" }
          "#{message(changed)} / #{message(attempt { fiber.resume })}"
        end
      )

      expect(output).to eq('"red" / call abandoned in the child of a fork')
      expect(scheduler.completed).to eq(scheduler.offloaded)
    end

    it "restores the channel mask that a call of another fiber set in the child of a fork", if: offloading && !Gem.win_platform? do
      image = red_image

      output = abandon_in_child(
        -> { image.blur_channel(0, 1, Magick::GreenChannel) },
        lambda do |fiber|
          negated = image.negate.pixel_color(0, 0).to_color
          image.destroy!
          "#{negated} / #{message(attempt { fiber.resume })}"
        end
      )

      expect(output).to eq("#{red_image.negate.pixel_color(0, 0).to_color} / call abandoned in the child of a fork")
    end

    it "unlinks the images that a call of another fiber linked in the child of a fork", if: offloading && !Gem.win_platform? do
      list = Magick::ImageList.new
      3.times { list << described_class.new(20, 20) }

      output = abandon_in_child(
        -> { list.average },
        lambda do |fiber|
          written = Dir.mktmpdir do |dir|
            list[0].write(File.join(dir, "first.gif"))
            Dir.children(dir).join(",")
          end
          list[1].destroy!
          "#{written} / #{message(attempt { fiber.resume })}"
        end
      )

      expect(output).to eq("first.gif / call abandoned in the child of a fork")
    end

    it "leaves the list of a call of another fiber alone when the fiber resumes after the child of a fork destroys its first image", if: offloading && !Gem.win_platform? do
      list = Magick::ImageList.new
      3.times { list << described_class.new(20, 20) }

      output = abandon_in_child(
        -> { list.average },
        lambda do |fiber|
          list[0].destroy!
          message(attempt { fiber.resume })
        end
      )

      expect(output).to eq("call abandoned in the child of a fork")
    end

    it "leaves the image of an in-place call of another fiber alone when the fiber resumes after the child of a fork destroys it", if: offloading && !Gem.win_platform? do
      image = described_class.new(20, 20)

      output = abandon_in_child(
        -> { image.quantum_operator(Magick::AddQuantumOperator, 1, Magick::GreenChannel) },
        lambda do |fiber|
          image.destroy!
          message(attempt { fiber.resume })
        end
      )

      expect(output).to eq("call abandoned in the child of a fork")
    end

    it "leaves a list of the child of a fork alone when a call of another fiber that linked its image resumes", if: offloading && !Gem.win_platform? do
      red = red_image
      list = Magick::ImageList.new << red << described_class.new(10, 10)
      expected = (Magick::ImageList.new << blue_image << red_image).average.pixel_color(0, 0).to_color

      output = abandon_in_child(
        -> { list.average },
        lambda do |fiber|
          other = Magick::ImageList.new << blue_image << red
          average = nil
          scheduler.before_next_operation { fiber.resume }
          # The child of a fork has no scheduler set on the thread.
          Fiber.set_scheduler(scheduler)
          Fiber.schedule { average = other.average }
          scheduler.drain
          "#{average.pixel_color(0, 0).to_color} / #{fiber.alive?}"
        end
      )

      expect(output).to eq("#{expected} / false")
    end

    it "restores the background color that splice set for a call of another fiber in the child of a fork", if: offloading && !Gem.win_platform? do
      image = described_class.new(20, 20) { |info| info.background_color = "white" }

      output = abandon_in_child(
        -> { image.splice(1, 1, 2, 2, "red") },
        lambda do |fiber|
          restored = image.background_color
          image.destroy!
          blue = described_class.new(20, 20) { |info| info.background_color = "blue" }
          "#{restored} / #{message(attempt { fiber.resume })} / #{blue.background_color}"
        end
      )

      white = described_class.new(1, 1) { |info| info.background_color = "white" }.background_color
      blue = described_class.new(1, 1) { |info| info.background_color = "blue" }.background_color
      expect(output).to eq("#{white} / call abandoned in the child of a fork / #{blue}")
    end

    it "frees the result of a call that finished before the child of a fork abandoned it", if: offloading && !Gem.win_platform? do
      finishing = Class.new(OffloadingScheduler) do
        def blocking_operation_wait(work)
          Fiber.new(blocking: true) { work.call }.resume
          Fiber.yield
        end
      end.new
      GC.start
      empty = pixel_cache_size
      image = described_class.new(1000, 1000)

      output = abandon_in_child(
        -> { image.gaussian_blur(0, 0.5) },
        lambda do |fiber|
          abandoned = message(attempt { fiber.resume })
          image.destroy!
          GC.start
          "#{abandoned} / #{pixel_cache_size <= empty}"
        end,
        with: finishing
      )

      expect(output).to eq("call abandoned in the child of a fork / true")
    end

    it "raises what the scheduler raises into a call of another fiber in the child of a fork", if: offloading && !Gem.win_platform? do
      list = Magick::ImageList.new
      3.times { list << described_class.new(20, 20) }
      stopped = cancelled

      output = abandon_in_child(
        -> { list.average },
        lambda do |fiber|
          list[1].destroy!
          result = attempt { fiber.raise(stopped) }
          result.is_a?(stopped) ? "stopped" : message(result)
        end
      )

      expect(output).to eq("stopped")
    end

    it "keeps the marks of a call in the child of a fork made before any call was offloaded", if: offloading && !Gem.win_platform? do
      script = <<~RUBY
        image = Magick::Image.new(200, 200)
        pid = fork do
          scheduler = OffloadingScheduler.new
          seen = nil
          scheduler.before_next_operation do
            seen = begin
              image.background_color = "red"
              "changed"
            rescue RuntimeError => e
              e.message
            end
          end
          scheduler.run { image.gaussian_blur(0, 10) }
          $stdout.puts(seen)
          $stdout.flush
          exit!(0)
        end
        Process.wait(pid)
      RUBY
      output, errors, status = Open3.capture3(*rmagick_command(script, "offloading_scheduler"))

      expect(status).to be_success, errors
      expect(output).to eq("object is in use by another fiber\n"), errors
    end

    it "lets another fiber read an image that a call reads" do
      image = described_class.new(200, 200)
      reads = nil
      scheduler.before_next_operation do
        Fiber.schedule do
          reads = [image.pixel_color(0, 0).class, image.get_pixels(0, 0, 2, 2).size, image.columns, Fiber.blocking { image.columns }]
        end
      end

      result = scheduler.run { image.gaussian_blur(0, 5) }

      expect(reads).to eq([Magick::Pixel, 4, 200, 200])
      expect(result.columns).to eq(200)
    end

    it "does not let another fiber initialize an image that a call reads" do
      image = described_class.new(200, 200)
      other = described_class.new(10, 10)
      errors = nil
      scheduler.before_next_operation do
        Fiber.schedule do
          errors = [attempt { image.__send__(:initialize, 10, 10) }, attempt { image.__send__(:initialize_copy, other) }]
        end
      end

      result = scheduler.run { image.gaussian_blur(0, 5) }

      expect(errors).to all(in_use)
      expect(result.columns).to eq(200)
      expect(image.columns).to eq(200)
    end

    it "does not let another fiber copy a Draw whose pattern a call uses" do
      image = red_image
      draw = Magick::Draw.new
      draw.fill_pattern = blue_image
      draw.rectangle(0, 0, 9, 9)
      error = nil
      scheduler.before_next_operation { Fiber.schedule { error = attempt { draw.dup } } }

      scheduler.run { draw.draw(image) }

      expect(error).to in_use
    end

    it "does not let a Draw setter write while converting its argument starts a call that uses the Draw" do
      image = red_image
      draw = Magick::Draw.new
      draw.fill("blue").rectangle(0, 0, 9, 9)
      color = Object.new
      color.define_singleton_method(:to_str) do
        Fiber.schedule { draw.draw(image) }
        "green"
      end

      error = scheduler.run { attempt { draw.fill = color } }

      expect(error).to in_use
    end

    it "does not let initialize_copy replace a Draw that a call starts to use while it copies the patterns" do
      image = red_image
      draw = Magick::Draw.new
      draw.fill("blue").rectangle(0, 0, 9, 9)
      original = Magick::Draw.new
      original.fill_pattern = blue_image
      started = false
      allow(Thread).to receive(:handle_interrupt).and_wrap_original do |handle_interrupt, *args, &block|
        unless started
          started = true
          Fiber.schedule { draw.draw(image) }
        end
        handle_interrupt.call(*args, &block)
      end

      error = scheduler.run { attempt { draw.__send__(:initialize_copy, original) } }

      expect(error).to in_use
      expect(image.pixel_color(5, 5).to_color).to eq(blue_image.pixel_color(5, 5).to_color)
    end

    it "does not let another fiber initialize a Draw that a call uses" do
      image = red_image
      draw = Magick::Draw.new
      draw.fill("blue").rectangle(0, 0, 9, 9)
      errors = nil
      scheduler.before_next_operation do
        Fiber.schedule do
          errors = [attempt { draw.__send__(:initialize) }, attempt { draw.__send__(:initialize_copy, Magick::Draw.new) }]
        end
      end

      scheduler.run { draw.draw(image) }

      expect(errors).to all(in_use)
      expect(image.pixel_color(5, 5).to_color).to eq(blue_image.pixel_color(5, 5).to_color)
    end

    it "does not let marshal_load write while converting a value starts a call that uses the Draw" do
      image = red_image
      draw = Magick::Draw.new
      draw.fill("blue").rectangle(0, 0, 9, 9)
      dump = draw.marshal_dump
      pointsize = Struct.new(:draw, :image) do
        def to_f
          Fiber.schedule { draw.draw(image) }
          30.0
        end
      end.new(draw, image)

      error = scheduler.run { attempt { draw.marshal_load(dump.merge(pointsize: pointsize)) } }

      expect(error).to in_use
      expect(draw.marshal_dump[:pointsize]).to eq(dump[:pointsize])
    end

    it "does not let another fiber load a Draw that a call uses" do
      image = red_image
      draw = Magick::Draw.new
      draw.fill("blue").rectangle(0, 0, 9, 9)
      error = nil
      scheduler.before_next_operation { Fiber.schedule { error = attempt { draw.marshal_load(Magick::Draw.new.marshal_dump) } } }

      scheduler.run { draw.draw(image) }

      expect(error).to in_use
      expect(image.pixel_color(5, 5).to_color).to eq(blue_image.pixel_color(5, 5).to_color)
    end

    it "does not let another fiber's call read an image that a call reads" do
      image = described_class.new(200, 200)
      error = nil
      scheduler.before_next_operation { Fiber.schedule { error = attempt { image.blur_image } } }

      result = scheduler.run { image.gaussian_blur(0, 5) }

      expect(error).to in_use
      expect(result.columns).to eq(200)
      expect(image.blur_image.columns).to eq(200)
    end

    it "lets another fiber's call read a copy of an image that a call reads" do
      image = described_class.new(200, 200)
      copy = image.dup
      result = nil
      scheduler.before_next_operation { Fiber.schedule { result = attempt { copy.blur_image } } }

      scheduler.run { image.gaussian_blur(0, 5) }

      expect(result.columns).to eq(200)
    end

    it "does not let another fiber read an image that a call reads in a call that stays on its thread" do
      image = described_class.new(200, 200)
      error = nil
      scheduler.before_next_operation { Fiber.schedule { error = attempt { Fiber.blocking { image.blur_image } } } }

      scheduler.run { image.gaussian_blur(0, 5) }

      expect(error).to in_use
    end

    it "lets two fibers measure text without an image at once" do
      result = nil
      scheduler.before_next_operation { Fiber.schedule { result = attempt { Magick::Draw.new.get_type_metrics("abc") } } }

      scheduler.run { Magick::Draw.new.get_type_metrics("abc") }

      expect(result).to be_instance_of(Magick::TypeMetric)
    end

    it "lets two fibers' calls read the same kernel" do
      kernel = Magick::KernelInfo.new("Disk")
      first = described_class.new(100, 100)
      second = described_class.new(100, 100)
      result = nil
      scheduler.before_next_operation { Fiber.schedule { result = attempt { second.morphology(Magick::DilateMorphology, 1, kernel) } } }

      scheduler.run { first.morphology(Magick::DilateMorphology, 1, kernel) }

      expect(result).to be_instance_of(described_class)
    end

    it "does not let another fiber change or destroy an image that a call reads" do
      image = described_class.new(200, 200)
      other = red_image
      errors = nil
      scheduler.before_next_operation do
        Fiber.schedule do
          errors = [
            attempt { image.destroy! },
            attempt { image.resize!(50, 50) },
            attempt { image.compare_channel(other, Magick::MeanAbsoluteErrorMetric) }
          ]
        end
      end

      result = scheduler.run { image.gaussian_blur(0, 5) }

      expect(errors).to all(in_use)
      expect(image).not_to be_destroyed
      expect(image.columns).to eq(200)
      expect(result.columns).to eq(200)
    end

    it "does not let another fiber use an image that a call changes" do
      image = described_class.new(200, 200)
      errors = nil
      scheduler.before_next_operation do
        Fiber.schedule do
          errors = [
            attempt { image.pixel_color(0, 0) },
            attempt { image.blur_image },
            attempt { Fiber.blocking { image.columns } },
            attempt { image.destroy! }
          ]
        end
      end

      scheduler.run { image.resize!(100, 100) }

      expect(errors).to all(in_use)
      expect(image.columns).to eq(100)
    end

    it "lets a fiber use an image while a call is in flight on another image" do
      first = described_class.new(20, 20)
      second = described_class.new(200, 200)
      scheduler.before_next_operation do
        Fiber.schedule { first.destroy! }
      end

      scheduler.run { second.gaussian_blur(0, 5) }

      expect(first).to be_destroyed
    end

    it "does not let another fiber composite with an image that a call reads" do
      src = described_class.new(200, 200)
      dst = described_class.new(50, 50)
      error = nil
      scheduler.before_next_operation do
        Fiber.schedule { error = attempt { dst.composite_affine(src, Magick::AffineMatrix.new(1, 0, 0, 1, 0, 0)) } }
      end

      scheduler.run do
        src.gaussian_blur(0, 5)
        dst.destroy!
      end

      expect(error).to in_use
      expect(dst).to be_destroyed
    end

    it "does not let another fiber read an image as an argument while a call changes it" do
      src = red_image
      dst = described_class.new(10, 10)
      error = nil
      scheduler.before_next_operation do
        Fiber.schedule { error = attempt { dst.composite(src, 0, 0, Magick::CopyCompositeOp) } }
      end

      scheduler.run { src.colorspace = Magick::CMYKColorspace }

      expect(error).to in_use
    end

    it "does not let another fiber read an image while a call changes its channel mask", if: offloading && Gem::Version.new(Magick::IMAGEMAGICK_VERSION) >= Gem::Version.new("7.0.0") do
      image = red_image
      other = blue_image
      error = nil
      scheduler.before_next_operation { Fiber.schedule { error = attempt { other.difference(image) } } }

      scheduler.run { image.blur_channel(0, 1, Magick::GreenChannel) }

      expect(error).to in_use
      expect(other.difference(image)).not_to eq([0.0, 0.0, 0.0])
    end

    it "does not let another fiber read an image while compare_channel sets its distortion" do
      image = red_image
      other = blue_image
      error = nil
      scheduler.before_next_operation { Fiber.schedule { error = attempt { image.blur_image } } }

      scheduler.run { image.compare_channel(other, Magick::MeanAbsoluteErrorMetric) }

      expect(error).to in_use
    end

    it "does not let another fiber draw on an image that a call reads" do
      image = red_image
      draw = Magick::Draw.new
      draw.fill("blue").rectangle(0, 0, 9, 9)
      error = nil
      scheduler.before_next_operation { Fiber.schedule { error = attempt { draw.draw(image) } } }

      scheduler.run { image.blur_image }

      expect(error).to in_use
      expect(image.pixel_color(5, 5).to_color).to eq(red_image.pixel_color(5, 5).to_color)
    end

    it "does not let another fiber remap an image that a call reads" do
      image = red_image
      palette = blue_image
      images = Magick::ImageList.new << image
      error = nil
      scheduler.before_next_operation { Fiber.schedule { error = attempt { images.remap(palette) } } }

      scheduler.run { image.blur_image }

      expect(error).to in_use
      expect(image.pixel_color(0, 0).red).to eq(Magick::QuantumRange)
    end

    it "does not let another fiber remap with a palette that a call reads" do
      image = red_image
      palette = blue_image
      images = Magick::ImageList.new << image
      error = nil
      scheduler.before_next_operation { Fiber.schedule { error = attempt { images.remap(palette) } } }

      scheduler.run { palette.blur_image }

      expect(error).to in_use
      expect(image.pixel_color(0, 0).red).to eq(Magick::QuantumRange)
    end

    it "does not let another fiber append a list with a member that a call reads" do
      images = Magick::ImageList.new << red_image << red_image
      error = nil
      scheduler.before_next_operation { Fiber.schedule { error = attempt { images.append(false) } } }

      scheduler.run { images[1].blur_image }

      expect(error).to in_use
      expect(images.append(false).columns).to eq(20)
    end

    it "does not let another fiber change an overlay that a call reads" do
      image = described_class.new(50, 50)
      overlay = described_class.new(200, 200)
      error = nil
      scheduler.before_next_operation { Fiber.schedule { error = attempt { image.blend(overlay, 0.5) } } }

      scheduler.run { overlay.blur_image(0, 3) }

      expect(error).to in_use
    end

    it "does not let another fiber change a Draw that an annotation uses" do
      image = described_class.new(100, 40)
      expected = described_class.new(100, 40)
      draw = Magick::Draw.new
      draw.pointsize = 30
      draw.dup.annotate(expected, 0, 0, 5, 30, "HELLO")
      error = nil
      scheduler.before_next_operation { Fiber.schedule { error = attempt { draw.pointsize = 2 } } }

      scheduler.run { draw.annotate(image, 0, 0, 5, 30, "HELLO") }

      expect(error).to in_use
      expect(image.signature).to eq(expected.signature)
    end

    it "keeps both annotations when the block annotates with the same Draw" do
      first = described_class.new(100, 40)
      second = described_class.new(100, 40)
      expected = described_class.new(100, 40)
      draw = Magick::Draw.new
      draw.pointsize = 30
      draw.dup.annotate(expected, 0, 0, 5, 30, "HELLO")

      scheduler.run do
        draw.annotate(first, 0, 0, 5, 30, "HELLO") do
          draw.annotate(second, 0, 0, 5, 30, "HELLO")
        end
      end

      expect(second.signature).to eq(expected.signature)
      expect(first.signature).to eq(expected.signature)
    end

    it "does not let another fiber change the options of a montage in progress" do
      images = Magick::ImageList.new << red_image << blue_image
      options = nil
      error = nil
      scheduler.before_next_operation { Fiber.schedule { error = attempt { options.title = "x" } } }

      scheduler.run { images.montage { |montage| options = montage } }

      expect(error).to in_use
    end

    it "does not let another fiber change the options of a polaroid in progress" do
      image = red_image
      options = nil
      errors = nil
      scheduler.before_next_operation do
        Fiber.schedule do
          errors = [
            attempt { options.font = "Helvetica" },
            attempt { options.shadow_color = "blue" },
            attempt { options.__send__(:initialize) }
          ]
        end
      end

      scheduler.run { image.polaroid { |polaroid| options = polaroid } }

      expect(errors).to all(in_use)
    end

    it "keeps two lists that share an image apart when another fiber appends the second" do
      shared = red_image
      first = Magick::ImageList.new << shared << blue_image
      second = Magick::ImageList.new << shared << blue_image
      error = nil
      scheduler.before_next_operation { Fiber.schedule { error = attempt { second.append(false) } } }

      result = scheduler.run { first.append(false) }

      expect(error).to in_use
      expect(result.columns).to eq(20)
      expect((Magick::ImageList.new << shared).append(false).columns).to eq(10)
      expect(second.append(false).columns).to eq(20)
    end

    it "does not let another fiber set an artifact on an image that a call reads" do
      image = described_class.new(50, 50)
      overlay = described_class.new(200, 200)
      errors = nil
      scheduler.before_next_operation do
        Fiber.schedule do
          errors = [
            attempt { image.composite_mathematics(overlay, 1, 0, 0, 0, Magick::CenterGravity) },
            attempt { overlay.deskew(0.4, 10) }
          ]
        end
      end

      scheduler.run { overlay.blur_image(0, 3) }

      expect(errors).to all(in_use)
      expect(%w[compose:args deskew:auto-crop].map { |key| overlay.artifact(key) }).to all(be(nil))
    end

    it "does not let another fiber change the offset of an image that stegano reads" do
      image = described_class.read(FLOWER_HAT).first.resize(80, 60)
      watermark = image.resize(10, 10).quantize(2, Magick::GRAYColorspace)
      expected = image.stegano(watermark, 0)
      error = nil
      scheduler.before_next_operation { Fiber.schedule { error = attempt { image.stegano(watermark, 7) } } }

      result = scheduler.run { image.stegano(watermark, 0) }

      expect(error).to in_use
      expect(result.signature).to eq(expected.signature)
    end

    it "does not let another fiber destroy an image that it removes from a list being written" do
      first = red_image
      second = blue_image
      images = Magick::ImageList.new << first << second
      error = nil

      Dir.mktmpdir do |dir|
        scheduler.before_next_operation do
          Fiber.schedule do
            images.delete_at(1)
            scheduler.before_next_operation { error = attempt { second.destroy! } }
          end
        end

        scheduler.run { images.write("#{dir}/out.jpg") }

        expect(error).to in_use
        expect(Dir.children(dir).sort).to eq(%w[out-0.jpg out-1.jpg])
      end
    end

    it "does not let another fiber destroy an image while add_compose_mask sets the mask" do
      image = red_image
      mask = blue_image
      error = nil
      scheduler.before_next_operation { Fiber.schedule { error = attempt { image.destroy! } } }

      scheduler.run { image.add_compose_mask(mask) }

      expect(error).to in_use
      expect(image).not_to be_destroyed
    end

    it "does not let another fiber freeze an image while add_compose_mask sets the mask" do
      image = red_image
      mask = blue_image
      error = nil
      scheduler.before_next_operation { Fiber.schedule { error = attempt { image.freeze } } }

      scheduler.run { image.add_compose_mask(mask) }

      expect(error).to in_use
      expect(image).not_to be_frozen
    end

    it "does not let another fiber destroy the mask while add_compose_mask reads it" do
      image = red_image
      mask = blue_image
      error = nil
      scheduler.before_next_operation { Fiber.schedule { error = attempt { mask.destroy! } } }

      scheduler.run { image.add_compose_mask(mask) }

      expect(error).to in_use
      expect(mask).not_to be_destroyed
    end

    it "does not let another fiber destroy an image while mask resizes the mask" do
      image = red_image
      mask = described_class.new(5, 5)
      error = nil
      scheduler.before_next_operation { Fiber.schedule { error = attempt { image.destroy! } } }

      scheduler.run { image.mask(mask) }

      expect(error).to in_use
      expect(image).not_to be_destroyed
    end

    it "does not let another fiber destroy an image while profile! decodes the profile" do
      image = red_image
      error = nil
      scheduler.before_next_operation { Fiber.schedule { error = attempt { image.destroy! } } }

      scheduler.run { image.profile!("iptc", "xxx") }

      expect(error).to in_use
      expect(image).not_to be_destroyed
    end

    it "does not let another fiber destroy the other image while <=> computes a signature" do
      first = red_image
      second = blue_image
      error = nil
      scheduler.before_next_operation { Fiber.schedule { error = attempt { second.destroy! } } }

      result = scheduler.run { first <=> second }

      expect(error).to in_use
      expect(result).to eq(first <=> blue_image)
    end

    it "does not let another fiber destroy an image while wet_floor crops its reflection" do
      image = red_image
      error = nil
      scheduler.before_next_operation do
        scheduler.before_next_operation { Fiber.schedule { error = attempt { image.destroy! } } }
      end

      result = scheduler.run { image.wet_floor }

      expect(error).to in_use
      expect(result.columns).to eq(10)
    end

    it "keeps the images of a list that another fiber clears while append reads them" do
      images = Magick::ImageList.new
      3.times { images << red_image }
      scheduler.before_next_operation do
        Fiber.schedule do
          images.clear
          GC.start
        end
      end

      result = scheduler.run { images.append(false) }

      expect(result.columns).to eq(30)
    end

    it "keeps the image of a list that another fiber clears while clut_channel reads it" do
      image = described_class.new(200, 200)
      clut = Magick::ImageList.new << described_class.new(16, 1)
      scheduler.before_next_operation do
        Fiber.schedule do
          clut.clear
          GC.start
        end
      end

      result = scheduler.run { image.clut_channel(clut) }

      expect(result).to be(image)
    end

    it "keeps the palette of a list that another fiber clears while ImageList#remap reads it" do
      images = Magick::ImageList.new << described_class.new(200, 200)
      palette = Magick::ImageList.new << blue_image
      scheduler.before_next_operation do
        Fiber.schedule do
          palette.clear
          GC.start
        end
      end

      result = scheduler.run { images.remap(palette) }

      expect(result).to be(images)
      expect(images.first.pixel_color(0, 0).blue).to eq(Magick::QuantumRange)
    end

    it "does not let another fiber change read options until the worker finishes" do
      options = nil
      error = nil
      scheduler.before_next_operation { Fiber.schedule { error = attempt { options.size = "30x30" } } }

      images = scheduler.run do
        described_class.read("xc:red") do |info|
          options = info
          info.size = "5x5"
        end
      end

      expect(error).to in_use
      expect(images.first.columns).to eq(5)
      expect(options.size).to eq("5x5")
    end

    it "does not let another fiber change options while decoding a blob" do
      blob = red_image.to_blob { |info| info.format = "PNG" }
      options = nil
      error = nil
      scheduler.before_next_operation { Fiber.schedule { error = attempt { options.quality = 1 } } }

      images = scheduler.run { described_class.from_blob(blob) { |info| options = info } }

      expect(error).to in_use
      expect(images.first.columns).to eq(10)
    end

    it "does not let another fiber change options while encoding a blob" do
      image = red_image
      options = nil
      error = nil
      scheduler.before_next_operation { Fiber.schedule { error = attempt { options.format = "JPEG" } } }

      blob = scheduler.run do
        image.to_blob do |info|
          options = info
          info.format = "PNG"
        end
      end

      expect(error).to in_use
      expect(described_class.from_blob(blob).first.format).to eq("PNG")
    end

    it "does not let another fiber change options while writing an image" do
      image = red_image
      options = nil
      error = nil
      scheduler.before_next_operation { Fiber.schedule { error = attempt { options.quality = 1 } } }

      Dir.mktmpdir do |dir|
        scheduler.run { image.write(File.join(dir, "image.png")) { |info| options = info } }
      end

      expect(error).to in_use
    end

    it "does not let another fiber change a morphology kernel until the worker finishes" do
      image = red_image
      kernel = Magick::KernelInfo.new("1:1")
      error = nil
      scheduler.before_next_operation { Fiber.schedule { error = attempt { kernel.scale(0, Magick::NoValue) } } }

      result = scheduler.run do
        image.morphology_channel(Magick::RedChannel, Magick::ConvolveMorphology, 1, kernel)
      end

      expect(error).to in_use
      expect(result.pixel_color(0, 0).red).to eq(Magick::QuantumRange)
    end

    it "does not let another fiber copy a kernel that a call changes" do
      kernel = Magick::KernelInfo.new("1:1")
      error = nil
      scheduler.before_next_operation { Fiber.schedule { error = attempt { kernel.dup } } }

      scheduler.run { kernel.scale(2, Magick::NoValue) }

      expect(error).to in_use
    end

    it "releases the options when a read is cancelled" do
      options = nil
      scheduler.cancel_next_operation(cancelled.new)

      expect do
        scheduler.run { described_class.read(FLOWER_HAT) { |info| options = info } }
      end.to raise_error(cancelled)

      expect { options.size = "5x5" }.not_to raise_error
    end

    it "releases the kernel when morphology is cancelled" do
      image = red_image
      kernel = Magick::KernelInfo.new("1:1")
      scheduler.cancel_next_operation(cancelled.new)

      expect do
        scheduler.run { image.morphology(Magick::ConvolveMorphology, 1, kernel) }
      end.to raise_error(cancelled)

      expect { kernel.scale(0, Magick::NoValue) }.not_to raise_error
    end

    it "restores the SIGCHLD handler when a cancelled read is unwound", if: offloading && RUBY_PLATFORM.match?(/darwin|freebsd/) do
      calls = 0
      previous = Signal.trap("CHLD") { calls += 1 }
      begin
        scheduler.cancel_next_operation(cancelled.new)
        expect { scheduler.run { described_class.read(FLOWER_HAT) } }.to raise_error(cancelled)

        Process.kill("CHLD", Process.pid)
        sleep(0.05)
        expect(calls).to eq(1)
      ensure
        Signal.trap("CHLD", previous)
      end
    end

    it "restores the SIGCHLD handler after overlapping reads", if: offloading && RUBY_PLATFORM.match?(/darwin|freebsd/) do
      calls = 0
      previous = Signal.trap("CHLD") { calls += 1 }
      begin
        scheduler.run do
          Fiber.schedule { described_class.read(FLOWER_HAT) }
          described_class.read(FLOWER_HAT)
        end
        expect(scheduler.offloaded.size).to eq(2)

        Process.kill("CHLD", Process.pid)
        sleep(0.05)
        expect(calls).to eq(1)
      ensure
        Signal.trap("CHLD", previous)
      end
    end

    it "keeps the bookkeeping per Ractor", if: offloading && TestHelpers::RACTOR_SCHEDULING do
      experimental = Warning[:experimental]
      Warning[:experimental] = false
      ractors = Array.new(4) do
        Ractor.new(described_class) do |image_class|
          image = image_class.new(5, 5)
          OffloadingScheduler.new.run { 200.times { image.blur_image.destroy! } }
          :ok
        end
      end

      expect(ractors.map(&:value)).to all(eq(:ok))
    ensure
      Warning[:experimental] = experimental
    end

    it "does not let another Ractor use a shared image while a call uses it", if: offloading && TestHelpers::RACTOR_SCHEDULING do
      experimental = Warning[:experimental]
      Warning[:experimental] = false
      image = Ractor.make_shareable(described_class.new(20, 20).freeze)
      seen = nil
      scheduler.before_next_operation do
        ractor = Ractor.new(image) do |shared|
          shared.blur_image(0, 1)
          :ran
        rescue StandardError => e
          e.message
        end
        seen = ractor.respond_to?(:value) ? ractor.value : ractor.take
      end

      scheduler.run { image.gaussian_blur(0, 1) }

      expect(seen).to eq("object is in use by another fiber")
    ensure
      Warning[:experimental] = experimental
    end

    # Ruby 4.0 can crash when a Ractor runs a Fiber scheduler after other Ractors have run one.
    it "drops the marks of another Ractor in the child of a fork", if: Gem::Version.new(RUBY_VERSION) >= Gem::Version.new("4.1") && !Gem.win_platform? do
      experimental = Warning[:experimental]
      Warning[:experimental] = false
      image = Ractor.make_shareable(described_class.new(20, 20).freeze)
      ready = Ractor::Port.new
      ractor = Ractor.new(image, ready) do |shared, ready_port|
        scheduler = OffloadingScheduler.new
        scheduler.before_next_operation do
          ready_port << :ready
          Fiber.blocking { Ractor.receive }
        end
        scheduler.run { shared.gaussian_blur(0, 1) }
        :done
      end
      ready.receive
      reader, writer = IO.pipe
      pid = fork do
        reader.close
        result = attempt { OffloadingScheduler.new.run { image.gaussian_blur(0, 1) } }
        writer.write(result.is_a?(StandardError) ? result.message : "ok")
      ensure
        writer.close
        exit!(0)
      end
      writer.close
      Process.wait(pid)
      output = reader.read
      reader.close
      ractor << :go

      expect(output).to eq("ok")
      expect(ractor.value).to eq(:done)
    ensure
      Warning[:experimental] = experimental
    end

    it "fetches the image after the write options block" do
      image = described_class.new(600, 600)

      Dir.mktmpdir do |dir|
        path = File.join(dir, "written.png")
        scheduler.run { image.write(path) { |_info| image.resize!(50, 50) } }

        expect(scheduler.offloaded.size).to eq(2)
        expect(described_class.read(path).first.columns).to eq(50)
      end
    end

    it "reads a blob that another fiber modifies meanwhile" do
      blob = described_class.new(500, 500).to_blob { |info| info.format = "PPM" }

      images = scheduler.run do
        Fiber.schedule do
          sleep(0.001)
          blob.replace("x")
        end
        described_class.from_blob(blob)
      end

      expect(images.first.columns).to eq(500)
      expect(blob).to eq("x")
    end
  end
end
